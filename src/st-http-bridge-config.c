/*
 * starter-http-bridge - st-http-bridge-config.c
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

#include "st-http-bridge-config.h"
#include "st-http-bridge-units.h"
#include "st-http-bridge-plugin-loader.h"

#include <string.h>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <gio/gio.h>
#include <starter/http-bridge/st-http-bridge-plugin.h>

#define LOGI(msg...) g_log ("http-bridge", G_LOG_LEVEL_INFO, msg)
#define LOGD(msg...) g_log ("http-bridge", G_LOG_LEVEL_DEBUG, msg)

static gchar *
node_text (xmlNodePtr node)
{
  xmlChar *content;
  gchar *out;

  content = xmlNodeGetContent (node);
  if (content == NULL)
    return g_strdup ("");
  out = g_strdup ((const gchar *) content);
  xmlFree (content);
  g_strstrip (out);
  return out;
}

static gboolean
parse_version (const gchar * text, STVersion * out, GError ** error)
{
  gchar *end = NULL;
  const gchar *p;
  unsigned long major, minor, micro;

  if (text == NULL || *text == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "empty service-version");
      return FALSE;
    }

  p = text;
  major = g_ascii_strtoull (p, &end, 10);
  if (end == p || *end != '.')
    goto invalid;
  p = end + 1;
  minor = g_ascii_strtoull (p, &end, 10);
  if (end == p || *end != '.')
    goto invalid;
  p = end + 1;
  micro = g_ascii_strtoull (p, &end, 10);
  if (end == p || *end != '\0')
    goto invalid;
  if (major > G_MAXUINT8 || minor > G_MAXUINT8 || micro > G_MAXUINT8)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "service-version components out of range");
      return FALSE;
    }

  out->major = (guint8) major;
  out->minor = (guint8) minor;
  out->micro = (guint8) micro;
  return TRUE;

invalid:
  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
	       "service-version must be MAJOR.MINOR.MICRO");
  return FALSE;
}

static gboolean
parse_global (STHTTPBridgeApp * app, xmlNodePtr node, GError ** error)
{
  xmlNodePtr child;

  for (child = node->children; child != NULL; child = child->next)
    {
      gchar *text;

      if (child->type != XML_ELEMENT_NODE)
	continue;

      text = node_text (child);

      if (xmlStrEqual (child->name, (const xmlChar *) "service-name"))
	{
	  g_free (app->service_name);
	  app->service_name = text;
	  text = NULL;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "service-version"))
	{
	  if (!parse_version (text, &app->service_version, error))
	    {
	      g_free (text);
	      return FALSE;
	    }
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "http-address"))
	{
	  g_free (app->http_address);
	  app->http_address = text;
	  text = NULL;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "http-port"))
	{
	  gchar *end = NULL;
	  unsigned long port = g_ascii_strtoull (text, &end, 10);

	  if (end == text || *end != '\0' || port == 0 || port > 65535)
	    {
	      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
			   "invalid http-port `%s'", text);
	      g_free (text);
	      return FALSE;
	    }
	  app->http_port = (guint) port;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "db-path"))
	{
	  g_free (app->db_path);
	  app->db_path = text;
	  text = NULL;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "api-token"))
	{
	  g_free (app->api_token);
	  if (text != NULL && *text != '\0')
	    app->api_token = text;
	  else
	    {
	      app->api_token = NULL;
	      g_free (text);
	    }
	  text = NULL;
	}
      else
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "unexpected element <%s> inside <global>",
		       (const char *) child->name);
	  g_free (text);
	  return FALSE;
	}

      g_free (text);
    }

  if (app->service_name == NULL || *app->service_name == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "service-name is required");
      return FALSE;
    }
  if (app->http_address == NULL)
    app->http_address = g_strdup ("127.0.0.1");
  if (app->http_port == 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "http-port is required");
      return FALSE;
    }
  if (app->db_path == NULL)
    app->db_path = g_strdup ("./http-bridge.db");

  return TRUE;
}

typedef struct
{
  gchar *description;
  STUnit unit;
  gdouble min;
  gdouble max;
  gdouble step;
  gdouble def_val;
  guint64 flags;
  gboolean have_unit;
  gboolean have_min;
  gboolean have_max;
  gboolean have_step;
  xmlNodePtr payload_node;	/* borrowed; optional <payload> */
} IoFields;

static void
io_fields_init (IoFields * f)
{
  memset (f, 0, sizeof (*f));
  f->description = g_strdup ("");
  f->unit = ST_UNIT_NULL;
}

static void
io_fields_clear (IoFields * f)
{
  g_free (f->description);
}

static STHTTPBridgePayloadCodec *
create_payload_codec (xmlNodePtr payload_node, GError ** error)
{
  xmlChar *plugin_attr;
  const gchar *plugin_id;
  GObject *obj;
  STHTTPBridgePayloadCodec *codec;

  if (payload_node == NULL)
    return NULL;

  plugin_attr = xmlGetProp (payload_node, (const xmlChar *) "plugin");
  if (plugin_attr == NULL || *plugin_attr == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "<payload> requires plugin attribute");
      if (plugin_attr != NULL)
	xmlFree (plugin_attr);
      return NULL;
    }
  plugin_id = (const gchar *) plugin_attr;

  obj =
    st_http_bridge_plugins_create (plugin_id,
				   ST_HTTP_BRIDGE_PLUGIN_CATEGORY_PAYLOAD,
				   error);
  if (obj == NULL)
    {
      xmlFree (plugin_attr);
      return NULL;
    }

  codec = ST_HTTP_BRIDGE_PAYLOAD_CODEC (obj);
  if (!st_http_bridge_payload_codec_configure (codec, payload_node, error))
    {
      g_object_unref (obj);
      xmlFree (plugin_attr);
      return NULL;
    }

  xmlFree (plugin_attr);
  return codec;
}

static gboolean
parse_io_children (xmlNodePtr node, IoFields * f, GError ** error)
{
  xmlNodePtr child;

  for (child = node->children; child != NULL; child = child->next)
    {
      gchar *text;

      if (child->type != XML_ELEMENT_NODE)
	continue;

      if (xmlStrEqual (child->name, (const xmlChar *) "payload"))
	{
	  if (f->payload_node != NULL)
	    {
	      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
			   "duplicate <payload> inside <%s>",
			   (const char *) node->name);
	      return FALSE;
	    }
	  f->payload_node = child;
	  continue;
	}

      text = node_text (child);

      if (xmlStrEqual (child->name, (const xmlChar *) "description"))
	{
	  g_free (f->description);
	  f->description = text;
	  text = NULL;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "unit"))
	{
	  if (!st_http_bridge_unit_parse (text, &f->unit, error))
	    {
	      g_free (text);
	      return FALSE;
	    }
	  f->have_unit = TRUE;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "min"))
	{
	  f->min = g_ascii_strtod (text, NULL);
	  f->have_min = TRUE;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "max"))
	{
	  f->max = g_ascii_strtod (text, NULL);
	  f->have_max = TRUE;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "step"))
	{
	  f->step = g_ascii_strtod (text, NULL);
	  f->have_step = TRUE;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "default"))
	{
	  f->def_val = g_ascii_strtod (text, NULL);
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "flags"))
	{
	  if (!st_http_bridge_flags_parse (text, &f->flags, error))
	    {
	      g_free (text);
	      return FALSE;
	    }
	}
      else
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "unexpected element <%s> inside <%s>",
		       (const char *) child->name, (const char *) node->name);
	  g_free (text);
	  return FALSE;
	}

      g_free (text);
    }

  if (!f->have_min || !f->have_max || !f->have_step)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "<%s> requires <min>, <max>, and <step>",
		   (const char *) node->name);
      return FALSE;
    }

  return TRUE;
}

static gboolean
parse_input (STHTTPBridgeApp * app, xmlNodePtr node, GError ** error)
{
  xmlChar *name_attr;
  const gchar *name;
  IoFields fields;
  STInput *input;

  name_attr = xmlGetProp (node, (const xmlChar *) "name");
  if (name_attr == NULL || *name_attr == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "<input> requires a non-empty name attribute");
      if (name_attr != NULL)
	xmlFree (name_attr);
      return FALSE;
    }
  name = (const gchar *) name_attr;

  if (g_hash_table_contains (app->inputs_by_name, name)
      || g_hash_table_contains (app->outputs_by_name, name))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_EXISTS,
		   "duplicate I/O name `%s'", name);
      xmlFree (name_attr);
      return FALSE;
    }

  io_fields_init (&fields);
  if (!parse_io_children (node, &fields, error))
    {
      io_fields_clear (&fields);
      xmlFree (name_attr);
      return FALSE;
    }

  input = st_input_new (name, fields.description, fields.unit,
			fields.min, fields.max, fields.step,
			fields.def_val, fields.flags, NULL);
  if (input == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "st_input_new failed for `%s'", name);
      io_fields_clear (&fields);
      xmlFree (name_attr);
      return FALSE;
    }

  if (fields.payload_node != NULL)
    {
      STHTTPBridgePayloadCodec *codec;

      codec = create_payload_codec (fields.payload_node, error);
      if (codec == NULL)
	{
	  g_object_unref (input);
	  io_fields_clear (&fields);
	  xmlFree (name_attr);
	  return FALSE;
	}
      g_hash_table_insert (app->input_codecs, g_strdup (name), codec);
    }

  io_fields_clear (&fields);
  g_ptr_array_add (app->inputs, input);
  g_hash_table_insert (app->inputs_by_name, g_strdup (name), input);
  LOGI ("input %s", name);
  xmlFree (name_attr);
  return TRUE;
}

static gboolean
parse_output (STHTTPBridgeApp * app, xmlNodePtr node, GError ** error)
{
  xmlChar *name_attr;
  const gchar *name;
  IoFields fields;
  STOutput *output;

  name_attr = xmlGetProp (node, (const xmlChar *) "name");
  if (name_attr == NULL || *name_attr == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "<output> requires a non-empty name attribute");
      if (name_attr != NULL)
	xmlFree (name_attr);
      return FALSE;
    }
  name = (const gchar *) name_attr;

  if (g_hash_table_contains (app->inputs_by_name, name)
      || g_hash_table_contains (app->outputs_by_name, name))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_EXISTS,
		   "duplicate I/O name `%s'", name);
      xmlFree (name_attr);
      return FALSE;
    }

  io_fields_init (&fields);
  if (!parse_io_children (node, &fields, error))
    {
      io_fields_clear (&fields);
      xmlFree (name_attr);
      return FALSE;
    }

  output = st_output_new (name, fields.description, fields.unit,
			  fields.min, fields.max, fields.step,
			  fields.def_val, fields.flags, NULL);
  if (output == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "st_output_new failed for `%s'", name);
      io_fields_clear (&fields);
      xmlFree (name_attr);
      return FALSE;
    }

  if (fields.payload_node != NULL)
    {
      STHTTPBridgePayloadCodec *codec;

      codec = create_payload_codec (fields.payload_node, error);
      if (codec == NULL)
	{
	  g_object_unref (output);
	  io_fields_clear (&fields);
	  xmlFree (name_attr);
	  return FALSE;
	}
      g_hash_table_insert (app->output_codecs, g_strdup (name), codec);
    }

  io_fields_clear (&fields);
  g_ptr_array_add (app->outputs, output);
  g_hash_table_insert (app->outputs_by_name, g_strdup (name), output);
  LOGI ("output %s", name);
  xmlFree (name_attr);
  return TRUE;
}

static gboolean
parse_list (STHTTPBridgeApp * app, xmlNodePtr node, const char *child_name,
	    gboolean (*parse_one) (STHTTPBridgeApp *, xmlNodePtr, GError **),
	    GError ** error)
{
  xmlNodePtr child;

  for (child = node->children; child != NULL; child = child->next)
    {
      if (child->type != XML_ELEMENT_NODE)
	continue;
      if (!xmlStrEqual (child->name, (const xmlChar *) child_name))
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "unexpected <%s> inside <%s>",
		       (const char *) child->name, (const char *) node->name);
	  return FALSE;
	}
      if (!parse_one (app, child, error))
	return FALSE;
    }
  return TRUE;
}

/*
 * Run config preprocessor (same idea as mqtt-bridge / STCS / STCA).
 * Template may contain {F} replaced with @path. On success returns stdout
 * (transfer full); on failure sets @error and returns NULL.
 */
static gchar *
st_http_bridge_config_run_preprocessor (const gchar * preprocessor, const gchar * path,
			    GError ** error)
{
  GString *cmd;
  gint spawn_argc = 0;
  gchar **spawn_argv = NULL;
  gchar *stdout_buf = NULL;
  gchar *stderr_buf = NULL;
  gint exit_status = 0;
  GError *local_error = NULL;
  gchar *result = NULL;

  cmd = g_string_new (preprocessor);
  g_string_replace (cmd, "{F}", path, 0);

  LOGD ("preprocessor command: `%s'", cmd->str);

  if (!g_shell_parse_argv (cmd->str, &spawn_argc, &spawn_argv, &local_error))
    {
      g_propagate_error (error, local_error);
      g_string_free (cmd, TRUE);
      return NULL;
    }
  g_string_free (cmd, TRUE);

  if (!g_spawn_sync (NULL, spawn_argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL,
		     &stdout_buf, &stderr_buf, &exit_status, &local_error))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "failed to run config preprocessor: %s",
		   local_error ? local_error->message : "unknown error");
      g_clear_error (&local_error);
      g_strfreev (spawn_argv);
      return NULL;
    }
  g_strfreev (spawn_argv);

  if (exit_status != 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "config preprocessor exited with status %d%s%s",
		   exit_status,
		   (stderr_buf && *stderr_buf) ? ": " : "",
		   (stderr_buf && *stderr_buf) ? stderr_buf : "");
      g_free (stdout_buf);
      g_free (stderr_buf);
      return NULL;
    }
  g_free (stderr_buf);

  if (stdout_buf == NULL || *stdout_buf == '\0')
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "config preprocessor produced empty output");
      g_free (stdout_buf);
      return NULL;
    }

  result = stdout_buf;
  return result;
}

gboolean
st_http_bridge_config_load (STHTTPBridgeApp * app, const gchar * path, GError ** error)
{
  xmlDocPtr doc = NULL;
  xmlNodePtr root;
  xmlNodePtr child;
  gboolean ok = FALSE;
  gchar *xml_text = NULL;

  g_return_val_if_fail (app != NULL, FALSE);
  g_return_val_if_fail (path != NULL, FALSE);

  st_http_bridge_plugins_init_builtins ();

  if (app->config_preprocessor != NULL && app->config_preprocessor[0] != '\0')
    {
      xml_text =
	st_http_bridge_config_run_preprocessor (app->config_preprocessor, path, error);
      if (xml_text == NULL)
	return FALSE;
      doc =
	xmlReadMemory (xml_text, (int) strlen (xml_text), path, NULL, 0);
      g_free (xml_text);
    }
  else
    doc = xmlReadFile (path, NULL, 0);

  if (doc == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "cannot parse XML `%s'", path);
      return FALSE;
    }

  root = xmlDocGetRootElement (doc);
  if (root == NULL || !xmlStrEqual (root->name, (const xmlChar *) "st-http-bridge"))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "root element must be <st-http-bridge>");
      goto out;
    }

  for (child = root->children; child != NULL; child = child->next)
    {
      if (child->type != XML_ELEMENT_NODE)
	continue;

      if (xmlStrEqual (child->name, (const xmlChar *) "global"))
	{
	  if (!parse_global (app, child, error))
	    goto out;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "inputs"))
	{
	  if (!parse_list (app, child, "input", parse_input, error))
	    goto out;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "outputs"))
	{
	  if (!parse_list (app, child, "output", parse_output, error))
	    goto out;
	}
      else
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "unexpected element <%s> inside <st-http-bridge>",
		       (const char *) child->name);
	  goto out;
	}
    }

  if (app->service_name == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "<global> is required");
      goto out;
    }

  g_free (app->config_path);
  app->config_path = g_strdup (path);
  ok = TRUE;

out:
  xmlFreeDoc (doc);
  return ok;
}
