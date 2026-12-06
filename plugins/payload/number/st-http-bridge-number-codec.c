/*
 * starter-http-bridge - st-http-bridge-number-codec.c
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
#include <stdlib.h>
#include <string.h>
#include <starter/http-bridge/st-http-bridge-payload-codec.h>
#include <starter/http-bridge/st-http-bridge-plugin.h>

#define ST_HTTP_BRIDGE_TYPE_NUMBER_CODEC (st_http_bridge_number_codec_get_type ())
G_DECLARE_FINAL_TYPE (STHTTPBridgeNumberCodec, st_http_bridge_number_codec,
		      ST_HTTP_BRIDGE, NUMBER_CODEC, STHTTPBridgePayloadCodec)
     struct _STHTTPBridgeNumberCodec
     {
       STHTTPBridgePayloadCodec parent;
       gchar *encode_prefix;
       gchar *encode_suffix;
     };

G_DEFINE_TYPE (STHTTPBridgeNumberCodec, st_http_bridge_number_codec,
	       ST_HTTP_BRIDGE_TYPE_PAYLOAD_CODEC)
     static gchar *node_text (xmlNodePtr node)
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
number_configure (STHTTPBridgePayloadCodec * codec, xmlNodePtr node,
		  GError ** error)
{
  STHTTPBridgeNumberCodec *self = ST_HTTP_BRIDGE_NUMBER_CODEC (codec);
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
      if (xmlStrEqual (child->name, (const xmlChar *) "encode-prefix"))
	{
	  g_free (self->encode_prefix);
	  self->encode_prefix = text;
	  text = NULL;
	}
      else if (xmlStrEqual (child->name, (const xmlChar *) "encode-suffix"))
	{
	  g_free (self->encode_suffix);
	  self->encode_suffix = text;
	  text = NULL;
	}
      g_free (text);
    }
  return TRUE;
}

static gboolean
number_decode (STHTTPBridgePayloadCodec * codec, const guint8 * buf,
	       gsize len, gdouble * val, guint64 * flags,
	       gboolean * flags_set, GError ** error)
{
  gchar *tmp;
  gchar *end = NULL;
  gdouble v;

  (void) codec;
  (void) flags;
  if (buf == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "empty payload");
      return FALSE;
    }
  tmp = g_strndup ((const gchar *) buf, len);
  g_strstrip (tmp);
  v = g_ascii_strtod (tmp, &end);
  if (end == tmp || (end != NULL && *end != '\0'))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "not a number: `%s'", tmp);
      g_free (tmp);
      return FALSE;
    }
  g_free (tmp);
  if (val != NULL)
    *val = v;
  if (flags_set != NULL)
    *flags_set = FALSE;
  return TRUE;
}

static gboolean
number_encode (STHTTPBridgePayloadCodec * codec, gdouble val, guint64 flags,
	       GBytes ** out, GError ** error)
{
  STHTTPBridgeNumberCodec *self = ST_HTTP_BRIDGE_NUMBER_CODEC (codec);
  gchar *p;

  (void) flags;
  (void) error;
  g_return_val_if_fail (out != NULL, FALSE);
  p = g_strdup_printf ("%s%.17g%s",
		       self->encode_prefix != NULL ? self->encode_prefix : "",
		       val,
		       self->encode_suffix != NULL ? self->encode_suffix : "");
  *out = g_bytes_new_take (p, strlen (p));
  return TRUE;
}

static void
st_http_bridge_number_codec_finalize (GObject * obj)
{
  STHTTPBridgeNumberCodec *self = ST_HTTP_BRIDGE_NUMBER_CODEC (obj);

  g_free (self->encode_prefix);
  g_free (self->encode_suffix);
  G_OBJECT_CLASS (st_http_bridge_number_codec_parent_class)->finalize (obj);
}

static void
st_http_bridge_number_codec_class_init (STHTTPBridgeNumberCodecClass * klass)
{
  GObjectClass *oc = G_OBJECT_CLASS (klass);
  STHTTPBridgePayloadCodecClass *pc =
    ST_HTTP_BRIDGE_PAYLOAD_CODEC_CLASS (klass);

  oc->finalize = st_http_bridge_number_codec_finalize;
  pc->configure = number_configure;
  pc->decode = number_decode;
  pc->encode = number_encode;
}

static void
st_http_bridge_number_codec_init (STHTTPBridgeNumberCodec * self)
{
  self->encode_prefix = NULL;
  self->encode_suffix = NULL;
}

STHTTPBridgePluginInfo *
st_http_bridge_number_codec_get_info (void)
{
  return st_http_bridge_plugin_info_new ("number",
					 ST_HTTP_BRIDGE_PLUGIN_CATEGORY_PAYLOAD,
					 "0.1.0");
}

GObject *
st_http_bridge_number_codec_create (void)
{
  return g_object_new (ST_HTTP_BRIDGE_TYPE_NUMBER_CODEC, NULL);
}
