/*
 * starter-http-bridge - test-config.c
 *
 * Unit tests for st_http_bridge_config_load (XML → STHTTPBridgeApp I/O).
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <string.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <starter/input.h>
#include <starter/output.h>

#include "st-http-bridge-app.h"
#include "st-http-bridge-config.h"

#ifndef SRCDIR
#error SRCDIR must be defined
#endif

static STHTTPBridgeApp *
app_new_empty (void)
{
  STHTTPBridgeApp *app;

  app = g_new0 (STHTTPBridgeApp, 1);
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
  return app;
}

static void
app_free_test (STHTTPBridgeApp * app)
{
  if (app == NULL)
    return;
  if (app->input_codecs != NULL)
    g_hash_table_unref (app->input_codecs);
  if (app->output_codecs != NULL)
    g_hash_table_unref (app->output_codecs);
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
  g_free (app);
}

static void
test_config_example (void)
{
  STHTTPBridgeApp *app;
  GError *error = NULL;
  gchar *path;
  STInput *in;
  STOutput *out;

  path = g_build_filename (SRCDIR, "examples",
			   "http-bridge.st-http-bridge.xml", NULL);
  app = app_new_empty ();
  g_assert_true (st_http_bridge_config_load (app, path, &error));
  g_assert_no_error (error);

  g_assert_cmpstr (app->service_name, ==, "ST:HttpBridge");
  g_assert_cmpuint (app->http_port, ==, 18766);
  g_assert_cmpstr (app->http_address, ==, "127.0.0.1");
  g_assert_cmpuint (app->inputs->len, ==, 2);
  g_assert_cmpuint (app->outputs->len, ==, 1);

  in = g_hash_table_lookup (app->inputs_by_name, "ManualSetpoint");
  g_assert_nonnull (in);
  g_assert_cmpfloat (st_input_get_val (in), ==, 20.0);

  out = g_hash_table_lookup (app->outputs_by_name, "HeatFeedback");
  g_assert_nonnull (out);

  app_free_test (app);
  g_free (path);
}

static void
test_config_missing_file (void)
{
  STHTTPBridgeApp *app;
  GError *error = NULL;

  app = app_new_empty ();
  g_assert_false (st_http_bridge_config_load (app, "/no/such/http-bridge.st-http-bridge.xml",
				  &error));
  g_assert_nonnull (error);
  g_clear_error (&error);
  app_free_test (app);
}

static void
test_config_api_token (void)
{
  STHTTPBridgeApp *app;
  GError *error = NULL;
  gchar *tmpdir;
  gchar *path;
  const gchar *xml =
    "<?xml version=\"1.0\"?>\n"
    "<st-http-bridge version=\"1\">\n"
    "  <global>\n"
    "    <service-name>ST:HttpBridgeTest</service-name>\n"
    "    <service-version>0.1.0</service-version>\n"
    "    <http-address>127.0.0.1</http-address>\n"
    "    <http-port>19876</http-port>\n"
    "    <db-path>./test.db</db-path>\n"
    "    <api-token>secret-token</api-token>\n"
    "  </global>\n"
    "  <inputs>\n"
    "    <input name=\"X\">\n"
    "      <description>x</description>\n"
    "      <unit>OnOff</unit>\n"
    "      <min>0</min><max>1</max><step>1</step>\n"
    "      <default>0</default><flags>0</flags>\n"
    "    </input>\n" "  </inputs>\n" "  <outputs/>\n" "</st-http-bridge>\n";

  tmpdir = g_dir_make_tmp ("hb-cfg-XXXXXX", &error);
  g_assert_no_error (error);
  path = g_build_filename (tmpdir, "t.st-http-bridge.xml", NULL);
  g_assert_true (g_file_set_contents (path, xml, -1, &error));
  g_assert_no_error (error);

  app = app_new_empty ();
  g_assert_true (st_http_bridge_config_load (app, path, &error));
  g_assert_no_error (error);
  g_assert_cmpstr (app->api_token, ==, "secret-token");
  g_assert_cmpuint (app->inputs->len, ==, 1);
  app_free_test (app);

  g_unlink (path);
  g_rmdir (tmpdir);
  g_free (path);
  g_free (tmpdir);
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/config/example", test_config_example);
  g_test_add_func ("/config/missing", test_config_missing_file);
  g_test_add_func ("/config/api-token", test_config_api_token);
  return g_test_run ();
}
