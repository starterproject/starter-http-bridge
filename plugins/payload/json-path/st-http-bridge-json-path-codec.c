/*
 * starter-http-bridge - st-http-bridge-json-path-codec.c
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

#include <gio/gio.h>
#include <string.h>
#include <json-glib/json-glib.h>
#include <starter/http-bridge/st-http-bridge-payload-codec.h>
#include <starter/http-bridge/st-http-bridge-plugin.h>

#define ST_HTTP_BRIDGE_TYPE_JSON_PATH_CODEC (st_http_bridge_json_path_codec_get_type ())
G_DECLARE_FINAL_TYPE (STHTTPBridgeJsonPathCodec, st_http_bridge_json_path_codec, ST_HTTP_BRIDGE,
		      JSON_PATH_CODEC, STHTTPBridgePayloadCodec)

struct _STHTTPBridgeJsonPathCodec
{
  STHTTPBridgePayloadCodec parent;
  gchar *path;
  gchar *flags_path;
};

G_DEFINE_TYPE (STHTTPBridgeJsonPathCodec, st_http_bridge_json_path_codec, ST_HTTP_BRIDGE_TYPE_PAYLOAD_CODEC)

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
json_path_configure (STHTTPBridgePayloadCodec * codec, xmlNodePtr node,
		     GError ** error)
{
  STHTTPBridgeJsonPathCodec *self = ST_HTTP_BRIDGE_JSON_PATH_CODEC (codec);
  xmlNodePtr child;

  (void) error;
  if (node == NULL)
    return TRUE;

  for (child = node->children; child != NULL; child = child->next)
    {
      gchar *text;

      if (child->type != XML_ELEMENT_NODE)
	continue;
      text = node_text (child);
      if (xmlStrEqual (child->name, (const xmlChar *) "path"))
	{
	  g_free (self->path);
	  self->path = text;
	  text = NULL;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "flags-path"))
	{
	  g_free (self->flags_path);
	  self->flags_path = text;
	  text = NULL;
	}
      g_free (text);
    }
  return TRUE;
}

static gboolean
extract_number (JsonNode * node, gdouble * out, GError ** error)
{
  if (node == NULL || !JSON_NODE_HOLDS_VALUE (node))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "JSONPath did not match a value");
      return FALSE;
    }
  switch (json_node_get_value_type (node))
    {
    case G_TYPE_INT64:
      *out = (gdouble) json_node_get_int (node);
      return TRUE;
    case G_TYPE_DOUBLE:
      *out = json_node_get_double (node);
      return TRUE;
    case G_TYPE_BOOLEAN:
      *out = json_node_get_boolean (node) ? 1.0 : 0.0;
      return TRUE;
    case G_TYPE_STRING:
      {
	const gchar *s = json_node_get_string (node);
	gchar *end = NULL;
	gdouble v = g_ascii_strtod (s, &end);

	if (end == s || (end != NULL && *end != '\0'))
	  {
	    g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
			 "string `%s' is not a number", s);
	    return FALSE;
	  }
	*out = v;
	return TRUE;
      }
    default:
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "unsupported JSON value type");
      return FALSE;
    }
}

static gboolean
json_path_decode (STHTTPBridgePayloadCodec * codec, const guint8 * buf, gsize len,
		  gdouble * val, guint64 * flags, gboolean * flags_set,
		  GError ** error)
{
  STHTTPBridgeJsonPathCodec *self = ST_HTTP_BRIDGE_JSON_PATH_CODEC (codec);
  JsonParser *parser;
  JsonNode *root;
  JsonNode *matched = NULL;
  GError *local = NULL;
  gboolean ok = FALSE;

  if (flags_set != NULL)
    *flags_set = FALSE;

  parser = json_parser_new ();
  if (!json_parser_load_from_data (parser, (const gchar *) buf, (gssize) len,
				   &local))
    {
      g_propagate_error (error, local);
      g_object_unref (parser);
      return FALSE;
    }

  root = json_parser_get_root (parser);
  matched = json_path_query (self->path, root, &local);
  if (matched == NULL)
    {
      g_propagate_error (error, local);
      g_object_unref (parser);
      return FALSE;
    }

  /* json_path_query returns an array node of matches */
  if (JSON_NODE_HOLDS_ARRAY (matched))
    {
      JsonArray *arr = json_node_get_array (matched);

      if (json_array_get_length (arr) < 1)
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "JSONPath `%s' matched nothing", self->path);
	  goto out;
	}
      if (!extract_number (json_array_get_element (arr, 0), val, error))
	goto out;
    }
  else if (!extract_number (matched, val, error))
    goto out;

  if (self->flags_path != NULL && *self->flags_path != '\0')
    {
      JsonNode *fnode;
      gdouble fval = 0;

      g_clear_error (&local);
      fnode = json_path_query (self->flags_path, root, &local);
      if (fnode != NULL)
	{
	  if (JSON_NODE_HOLDS_ARRAY (fnode))
	    {
	      JsonArray *arr = json_node_get_array (fnode);

	      if (json_array_get_length (arr) >= 1
		  && extract_number (json_array_get_element (arr, 0), &fval,
				     NULL))
		{
		  if (flags != NULL)
		    *flags = (guint64) fval;
		  if (flags_set != NULL)
		    *flags_set = TRUE;
		}
	    }
	  json_node_unref (fnode);
	}
      g_clear_error (&local);
    }

  ok = TRUE;
out:
  json_node_unref (matched);
  g_object_unref (parser);
  return ok;
}

static gboolean
json_path_encode (STHTTPBridgePayloadCodec * codec, gdouble val, guint64 flags,
		  GBytes ** out, GError ** error)
{
  STHTTPBridgeJsonPathCodec *self = ST_HTTP_BRIDGE_JSON_PATH_CODEC (codec);
  JsonBuilder *b;
  JsonGenerator *gen;
  gchar *data;
  gsize len;

  (void) error;
  g_return_val_if_fail (out != NULL, FALSE);

  /* Encode as {"val":…} or {"val":…,"flags":…} when using default paths;
   * for custom paths still emit a simple object with "val" for v1. */
  (void) self;
  b = json_builder_new ();
  json_builder_begin_object (b);
  json_builder_set_member_name (b, "val");
  json_builder_add_double_value (b, val);
  if (flags != 0)
    {
      json_builder_set_member_name (b, "flags");
      json_builder_add_int_value (b, (gint64) flags);
    }
  json_builder_end_object (b);

  gen = json_generator_new ();
  json_generator_set_root (gen, json_builder_get_root (b));
  data = json_generator_to_data (gen, &len);
  *out = g_bytes_new_take (data, len);
  g_object_unref (gen);
  g_object_unref (b);
  return TRUE;
}

static void
st_http_bridge_json_path_codec_finalize (GObject * obj)
{
  STHTTPBridgeJsonPathCodec *self = ST_HTTP_BRIDGE_JSON_PATH_CODEC (obj);

  g_free (self->path);
  g_free (self->flags_path);
  G_OBJECT_CLASS (st_http_bridge_json_path_codec_parent_class)->finalize (obj);
}

static void
st_http_bridge_json_path_codec_class_init (STHTTPBridgeJsonPathCodecClass * klass)
{
  GObjectClass *oc = G_OBJECT_CLASS (klass);
  STHTTPBridgePayloadCodecClass *pc = ST_HTTP_BRIDGE_PAYLOAD_CODEC_CLASS (klass);

  oc->finalize = st_http_bridge_json_path_codec_finalize;
  pc->configure = json_path_configure;
  pc->decode = json_path_decode;
  pc->encode = json_path_encode;
}

static void
st_http_bridge_json_path_codec_init (STHTTPBridgeJsonPathCodec * self)
{
  self->path = g_strdup ("$.val");
  self->flags_path = g_strdup ("$.flags");
}

STHTTPBridgePluginInfo *
st_http_bridge_json_path_codec_get_info (void)
{
  return st_http_bridge_plugin_info_new ("json-path", ST_HTTP_BRIDGE_PLUGIN_CATEGORY_PAYLOAD,
			       "0.1.0");
}

GObject *
st_http_bridge_json_path_codec_create (void)
{
  return g_object_new (ST_HTTP_BRIDGE_TYPE_JSON_PATH_CODEC, NULL);
}
