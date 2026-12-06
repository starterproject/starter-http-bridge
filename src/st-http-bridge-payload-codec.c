/*
 * starter-http-bridge - st-http-bridge-payload-codec.c
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, see <https://www.gnu.org/licenses/>.
 */

#include <starter/http-bridge/st-http-bridge-payload-codec.h>
#include <gio/gio.h>

G_DEFINE_TYPE (STHTTPBridgePayloadCodec, st_http_bridge_payload_codec, G_TYPE_OBJECT)

static void
st_http_bridge_payload_codec_class_init (STHTTPBridgePayloadCodecClass * klass)
{
  (void) klass;
}

static void
st_http_bridge_payload_codec_init (STHTTPBridgePayloadCodec * self)
{
  (void) self;
}

gboolean
st_http_bridge_payload_codec_configure (STHTTPBridgePayloadCodec * self, xmlNodePtr node,
			      GError ** error)
{
  STHTTPBridgePayloadCodecClass *klass;

  g_return_val_if_fail (ST_HTTP_BRIDGE_IS_PAYLOAD_CODEC (self), FALSE);
  klass = ST_HTTP_BRIDGE_PAYLOAD_CODEC_GET_CLASS (self);
  if (klass->configure == NULL)
    return TRUE;
  return klass->configure (self, node, error);
}

gboolean
st_http_bridge_payload_codec_decode (STHTTPBridgePayloadCodec * self, const guint8 * buf,
			   gsize len, gdouble * val, guint64 * flags,
			   gboolean * flags_set, GError ** error)
{
  STHTTPBridgePayloadCodecClass *klass;

  g_return_val_if_fail (ST_HTTP_BRIDGE_IS_PAYLOAD_CODEC (self), FALSE);
  klass = ST_HTTP_BRIDGE_PAYLOAD_CODEC_GET_CLASS (self);
  g_return_val_if_fail (klass->decode != NULL, FALSE);
  return klass->decode (self, buf, len, val, flags, flags_set, error);
}

gboolean
st_http_bridge_payload_codec_encode (STHTTPBridgePayloadCodec * self, gdouble val,
			   guint64 flags, GBytes ** out, GError ** error)
{
  STHTTPBridgePayloadCodecClass *klass;

  g_return_val_if_fail (ST_HTTP_BRIDGE_IS_PAYLOAD_CODEC (self), FALSE);
  klass = ST_HTTP_BRIDGE_PAYLOAD_CODEC_GET_CLASS (self);
  g_return_val_if_fail (klass->encode != NULL, FALSE);
  return klass->encode (self, val, flags, out, error);
}
