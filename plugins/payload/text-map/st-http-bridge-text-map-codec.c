/*
 * starter-http-bridge - st-http-bridge-text-map-codec.c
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
#include <starter/http-bridge/st-http-bridge-payload-codec.h>
#include <starter/http-bridge/st-http-bridge-plugin.h>

typedef struct
{
  gchar *text;
  gdouble value;
} TextMapEntry;

#define ST_HTTP_BRIDGE_TYPE_TEXT_MAP_CODEC (st_http_bridge_text_map_codec_get_type ())
G_DECLARE_FINAL_TYPE (STHTTPBridgeTextMapCodec, st_http_bridge_text_map_codec, ST_HTTP_BRIDGE,
		      TEXT_MAP_CODEC, STHTTPBridgePayloadCodec)

struct _STHTTPBridgeTextMapCodec
{
  STHTTPBridgePayloadCodec parent;
  GArray *entries;		/* TextMapEntry */
};

G_DEFINE_TYPE (STHTTPBridgeTextMapCodec, st_http_bridge_text_map_codec, ST_HTTP_BRIDGE_TYPE_PAYLOAD_CODEC)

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
text_map_configure (STHTTPBridgePayloadCodec * codec, xmlNodePtr node,
		    GError ** error)
{
  STHTTPBridgeTextMapCodec *self = ST_HTTP_BRIDGE_TEXT_MAP_CODEC (codec);
  xmlNodePtr child;

  if (node == NULL)
    return TRUE;

  for (child = node->children; child != NULL; child = child->next)
    {
      xmlChar *text_attr;
      xmlChar *value_attr;
      TextMapEntry e;
      gchar *end = NULL;

      if (child->type != XML_ELEMENT_NODE)
	continue;
      if (!xmlStrEqual (child->name, (const xmlChar *) "map"))
	continue;

      text_attr = xmlGetProp (child, (const xmlChar *) "text");
      value_attr = xmlGetProp (child, (const xmlChar *) "value");
      if (text_attr == NULL || value_attr == NULL)
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "text-map <map> requires text and value attributes");
	  if (text_attr)
	    xmlFree (text_attr);
	  if (value_attr)
	    xmlFree (value_attr);
	  return FALSE;
	}
      e.text = g_strdup ((const gchar *) text_attr);
      e.value = g_ascii_strtod ((const gchar *) value_attr, &end);
      xmlFree (text_attr);
      xmlFree (value_attr);
      if (end == (gchar *) value_attr)
	{
	  g_free (e.text);
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "invalid map value");
	  return FALSE;
	}
      g_array_append_val (self->entries, e);
    }

  /* Also support nested <map><text/><value/> from plan examples */
  for (child = node->children; child != NULL; child = child->next)
    {
      xmlNodePtr sub;
      gchar *text = NULL;
      gchar *value = NULL;
      TextMapEntry e;
      gchar *end = NULL;

      if (child->type != XML_ELEMENT_NODE
	  || !xmlStrEqual (child->name, (const xmlChar *) "map"))
	continue;
      if (xmlHasProp (child, (const xmlChar *) "text"))
	continue;		/* already handled */
      for (sub = child->children; sub != NULL; sub = sub->next)
	{
	  if (sub->type != XML_ELEMENT_NODE)
	    continue;
	  if (xmlStrEqual (sub->name, (const xmlChar *) "text"))
	    {
	      g_free (text);
	      text = node_text (sub);
	    }
	  else if (xmlStrEqual (sub->name, (const xmlChar *) "value"))
	    {
	      g_free (value);
	      value = node_text (sub);
	    }
	}
      if (text == NULL || value == NULL)
	{
	  g_free (text);
	  g_free (value);
	  continue;
	}
      e.text = text;
      e.value = g_ascii_strtod (value, &end);
      g_free (value);
      g_array_append_val (self->entries, e);
    }

  if (self->entries->len == 0)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "text-map requires at least one <map>");
      return FALSE;
    }
  return TRUE;
}

static gboolean
text_map_decode (STHTTPBridgePayloadCodec * codec, const guint8 * buf, gsize len,
		 gdouble * val, guint64 * flags, gboolean * flags_set,
		 GError ** error)
{
  STHTTPBridgeTextMapCodec *self = ST_HTTP_BRIDGE_TEXT_MAP_CODEC (codec);
  gchar *tmp;
  guint i;

  (void) flags;
  if (flags_set != NULL)
    *flags_set = FALSE;
  tmp = g_strndup ((const gchar *) buf, len);
  g_strstrip (tmp);
  for (i = 0; i < self->entries->len; i++)
    {
      TextMapEntry *e = &g_array_index (self->entries, TextMapEntry, i);

      if (g_strcmp0 (e->text, tmp) == 0)
	{
	  if (val != NULL)
	    *val = e->value;
	  g_free (tmp);
	  return TRUE;
	}
    }
  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
	       "text-map: unknown payload `%s'", tmp);
  g_free (tmp);
  return FALSE;
}

static gboolean
text_map_encode (STHTTPBridgePayloadCodec * codec, gdouble val, guint64 flags,
		 GBytes ** out, GError ** error)
{
  STHTTPBridgeTextMapCodec *self = ST_HTTP_BRIDGE_TEXT_MAP_CODEC (codec);
  guint i;

  (void) flags;
  g_return_val_if_fail (out != NULL, FALSE);
  for (i = 0; i < self->entries->len; i++)
    {
      TextMapEntry *e = &g_array_index (self->entries, TextMapEntry, i);

      if (e->value == val)
	{
	  *out = g_bytes_new (e->text, strlen (e->text));
	  return TRUE;
	}
    }
  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
	       "text-map: no text for value %g", val);
  return FALSE;
}

static void
clear_entry (gpointer data)
{
  TextMapEntry *e = data;

  g_free (e->text);
}

static void
st_http_bridge_text_map_codec_finalize (GObject * obj)
{
  STHTTPBridgeTextMapCodec *self = ST_HTTP_BRIDGE_TEXT_MAP_CODEC (obj);

  if (self->entries != NULL)
    g_array_unref (self->entries);
  G_OBJECT_CLASS (st_http_bridge_text_map_codec_parent_class)->finalize (obj);
}

static void
st_http_bridge_text_map_codec_class_init (STHTTPBridgeTextMapCodecClass * klass)
{
  GObjectClass *oc = G_OBJECT_CLASS (klass);
  STHTTPBridgePayloadCodecClass *pc = ST_HTTP_BRIDGE_PAYLOAD_CODEC_CLASS (klass);

  oc->finalize = st_http_bridge_text_map_codec_finalize;
  pc->configure = text_map_configure;
  pc->decode = text_map_decode;
  pc->encode = text_map_encode;
}

static void
st_http_bridge_text_map_codec_init (STHTTPBridgeTextMapCodec * self)
{
  self->entries = g_array_new (FALSE, FALSE, sizeof (TextMapEntry));
  g_array_set_clear_func (self->entries, clear_entry);
}

STHTTPBridgePluginInfo *
st_http_bridge_text_map_codec_get_info (void)
{
  return st_http_bridge_plugin_info_new ("text-map", ST_HTTP_BRIDGE_PLUGIN_CATEGORY_PAYLOAD,
			       "0.1.0");
}

GObject *
st_http_bridge_text_map_codec_create (void)
{
  return g_object_new (ST_HTTP_BRIDGE_TYPE_TEXT_MAP_CODEC, NULL);
}
