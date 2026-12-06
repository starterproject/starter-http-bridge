/*
 * starter-http-bridge - main.c
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "config.h"
#include "st-http-bridge-app.h"
#include "st-http-bridge-config.h"
#include "st-http-bridge-http.h"
#include "st-http-bridge-store.h"
#include "st-http-bridge-plugin-loader.h"

#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <gio/gio.h>
#include <starter/input.h>
#include <starter/output.h>
#include <starter/server.h>
#include <starter/mdns.h>

#define LOGI(msg...) g_log ("http-bridge", G_LOG_LEVEL_INFO, msg)

static STHTTPBridgeApp *g_app = NULL;

static void
print_version (void)
{
  g_print ("%s %s\n", PACKAGE_NAME, PACKAGE_VERSION);
  g_print ("Copyright (C) 2026 Christian Brunello.\n");
  g_print
    ("License GPLv3+: GNU GPL version 3 or later <https://gnu.org/licenses/gpl.html>\n"
     "This is free software: you are free to change and redistribute it.\n"
     "There is NO WARRANTY, to the extent permitted by law.\n");
}

#define ST_HTTP_BRIDGE_DEFAULT_CONFIG_PREPROCESSOR "m4 {F}"

static gboolean
parse_cli (gchar ** config_file, gchar ** config_preprocessor,
	   gboolean * show_version, int *argc, char ***argv, GError ** error)
{
  GOptionEntry entries[] = {
    {"config", 'c', 0, G_OPTION_ARG_FILENAME, config_file,
     "Path to the bridge configuration file", "FILE"},
    {"config-preprocessor", 'P', 0, G_OPTION_ARG_STRING, config_preprocessor,
     "Command to preprocess config ({F} = path); empty disables (default: m4 {F})",
     "CMD"},
    {"version", 'V', 0, G_OPTION_ARG_NONE, show_version,
     "Show software version and exit", NULL},
    {NULL}
  };
  GOptionContext *ctx;
  gboolean ok;

  ctx = g_option_context_new ("- STARTER HTTP Bridge");
  g_option_context_set_summary (ctx,
				"Peer daemon: STServer+mDNS I/O with JSON REST.");
  g_option_context_add_main_entries (ctx, entries, NULL);
  ok = g_option_context_parse (ctx, argc, argv, error);
  g_option_context_free (ctx);
  return ok;
}

/* CLI wins; else env; else default m4 {F}. Empty string keeps disabled. */
static void
resolve_config_preprocessor (gchar ** preprocessor_inout)
{
  if (*preprocessor_inout != NULL)
    return;
  {
    const gchar *env = g_getenv ("ST_HTTP_BRIDGE_CONFIG_PREPROCESSOR");

    if (env != NULL)
      *preprocessor_inout = g_strdup (env);
    else
      *preprocessor_inout =
	g_strdup (ST_HTTP_BRIDGE_DEFAULT_CONFIG_PREPROCESSOR);
  }
}

static void
on_signal (int signo)
{
  (void) signo;
  if (g_app != NULL && g_app->loop != NULL)
    g_main_loop_quit (g_app->loop);
}

static void
app_free (STHTTPBridgeApp * app)
{
  if (app == NULL)
    return;

  st_http_bridge_http_stop (app);
  g_clear_object (&app->mdns);
  g_clear_object (&app->server);
  if (app->store != NULL)
    {
      st_http_bridge_store_close (app->store);
      app->store = NULL;
    }
  g_clear_pointer (&app->input_codecs, g_hash_table_unref);
  g_clear_pointer (&app->output_codecs, g_hash_table_unref);
  if (app->inputs_by_name != NULL)
    g_hash_table_destroy (app->inputs_by_name);
  if (app->outputs_by_name != NULL)
    g_hash_table_destroy (app->outputs_by_name);
  if (app->inputs != NULL)
    g_ptr_array_unref (app->inputs);
  if (app->outputs != NULL)
    g_ptr_array_unref (app->outputs);
  g_free (app->config_path);
  g_free (app->service_name);
  g_free (app->http_address);
  g_free (app->db_path);
  g_free (app->api_token);
  g_free (app->config_preprocessor);
  if (app->loop != NULL)
    g_main_loop_unref (app->loop);
  g_free (app);
  st_http_bridge_plugins_shutdown ();
}

static gboolean
apply_persisted (STHTTPBridgeApp * app, GError ** error)
{
  guint i;

  for (i = 0; i < app->inputs->len; i++)
    {
      STInput *in = g_ptr_array_index (app->inputs, i);
      const gchar *name = st_input_get_name (in);
      gdouble val = 0;
      guint64 flags = 0;
      GError *local = NULL;

      if (!st_http_bridge_store_get (app->store, name, &val, &flags, &local))
	{
	  if (local != NULL
	      && g_error_matches (local, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
	    {
	      g_clear_error (&local);
	      continue;
	    }
	  g_propagate_error (error, local);
	  return FALSE;
	}

      if (!st_input_set_val (in, val, error)
	  || !st_input_set_flags (in, flags, error))
	return FALSE;
    }

  for (i = 0; i < app->outputs->len; i++)
    {
      STOutput *out = g_ptr_array_index (app->outputs, i);
      const gchar *name = st_output_get_name (out);
      gdouble val = 0;
      guint64 flags = 0;
      GError *local = NULL;

      if (!st_http_bridge_store_get (app->store, name, &val, &flags, &local))
	{
	  if (local != NULL
	      && g_error_matches (local, G_IO_ERROR, G_IO_ERROR_NOT_FOUND))
	    {
	      g_clear_error (&local);
	      continue;
	    }
	  g_propagate_error (error, local);
	  return FALSE;
	}

      if (!st_output_set_val (out, val, error)
	  || !st_output_set_flags (out, flags, error))
	return FALSE;
    }

  return TRUE;
}

static gboolean
start_peer (STHTTPBridgeApp * app, GError ** error)
{
  STServer *server;
  STMDNS *mdns;
  guint16 port;

  server = st_server_new (app->service_name, &app->service_version,
			  app->inputs, app->outputs);
  if (server == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "st_server_new failed");
      return FALSE;
    }

  if (!st_server_start (server, 0, error))
    {
      g_object_unref (server);
      return FALSE;
    }

  port = st_server_get_port (server);
  LOGI ("STServer `%s' on port %u", app->service_name, (unsigned) port);

  mdns = st_mdns_new_with_options (ST_MDNS_OPTION_NO_DISCOVERY);
  if (mdns == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "st_mdns_new_with_options failed");
      g_object_unref (server);
      return FALSE;
    }

  if (!st_mdns_publish_service (mdns, app->service_name, "_dbus._tcp", port))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "st_mdns_publish_service failed for `%s'",
		   app->service_name);
      g_object_unref (mdns);
      g_object_unref (server);
      return FALSE;
    }

  app->server = server;
  app->mdns = mdns;
  LOGI ("mDNS published %s._dbus._tcp port %u", app->service_name,
	(unsigned) port);
  return TRUE;
}

int
main (int argc, char **argv)
{
  STHTTPBridgeApp *app;
  gchar *config_path = NULL;
  gchar *config_preprocessor = NULL;
  gboolean show_version = FALSE;
  GError *error = NULL;

  g_set_prgname (argv[0] != NULL ? argv[0] : PACKAGE_NAME);

  if (!parse_cli (&config_path, &config_preprocessor, &show_version,
		  &argc, &argv, &error))
    {
      g_printerr ("%s: %s\n", g_get_prgname (), error->message);
      g_clear_error (&error);
      return 2;
    }

  if (show_version)
    {
      print_version ();
      g_free (config_path);
      g_free (config_preprocessor);
      return 0;
    }

  if (config_path == NULL)
    {
      g_printerr ("%s: missing required option --config\n", g_get_prgname ());
      g_free (config_preprocessor);
      return 2;
    }

  resolve_config_preprocessor (&config_preprocessor);

  app = g_new0 (STHTTPBridgeApp, 1);
  app->service_version.major = 1;
  app->config_preprocessor = config_preprocessor;
  config_preprocessor = NULL;
  app->inputs = g_ptr_array_new_with_free_func (g_object_unref);
  app->outputs = g_ptr_array_new_with_free_func (g_object_unref);
  app->inputs_by_name =
    g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
  app->outputs_by_name =
    g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
  app->input_codecs =
    g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_object_unref);
  app->output_codecs =
    g_hash_table_new_full (g_str_hash, g_str_equal, g_free, g_object_unref);

  if (!st_http_bridge_config_load (app, config_path, &error))
    {
      g_printerr ("%s: config: %s\n", g_get_prgname (), error->message);
      g_clear_error (&error);
      g_free (config_path);
      app_free (app);
      return 1;
    }
  g_free (config_path);

  app->store = st_http_bridge_store_open (app->db_path, &error);
  if (app->store == NULL)
    {
      g_printerr ("%s: store: %s\n", g_get_prgname (), error->message);
      g_clear_error (&error);
      app_free (app);
      return 1;
    }

  if (!apply_persisted (app, &error))
    {
      g_printerr ("%s: restore: %s\n", g_get_prgname (), error->message);
      g_clear_error (&error);
      app_free (app);
      return 1;
    }

  if (!start_peer (app, &error))
    {
      g_printerr ("%s: peer: %s\n", g_get_prgname (), error->message);
      g_clear_error (&error);
      app_free (app);
      return 1;
    }

  if (!st_http_bridge_http_start (app, &error))
    {
      g_printerr ("%s: http: %s\n", g_get_prgname (), error->message);
      g_clear_error (&error);
      app_free (app);
      return 1;
    }

  LOGI ("HTTP listening on %s:%u%s", app->http_address, app->http_port,
	(app->api_token != NULL && app->api_token[0] != '\0')
	? " (api-token required)" : " (no api-token)");

  app->loop = g_main_loop_new (NULL, FALSE);
  g_app = app;
  signal (SIGINT, on_signal);
  signal (SIGTERM, on_signal);

  g_main_loop_run (app->loop);

  g_app = NULL;
  app_free (app);
  return 0;
}
