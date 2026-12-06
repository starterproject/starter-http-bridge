/*
 * starter-http-bridge - st-http-bridge-payload-codec.h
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

#ifndef STARTER_HTTP_BRIDGE_PAYLOAD_CODEC_H_INCLUDED
#define STARTER_HTTP_BRIDGE_PAYLOAD_CODEC_H_INCLUDED

#include <glib-object.h>
#include <libxml/tree.h>

G_BEGIN_DECLS

#define ST_HTTP_BRIDGE_TYPE_PAYLOAD_CODEC \
  (st_http_bridge_payload_codec_get_type ())
G_DECLARE_DERIVABLE_TYPE (STHTTPBridgePayloadCodec,
			  st_http_bridge_payload_codec, ST_HTTP_BRIDGE,
			  PAYLOAD_CODEC, GObject)

struct _STHTTPBridgePayloadCodecClass
{
  GObjectClass parent_class;

  gboolean (*configure) (STHTTPBridgePayloadCodec * self, xmlNodePtr node,
			 GError ** error);
  gboolean (*decode) (STHTTPBridgePayloadCodec * self, const guint8 * buf,
		      gsize len, gdouble * val, guint64 * flags,
		      gboolean * flags_set, GError ** error);
  gboolean (*encode) (STHTTPBridgePayloadCodec * self, gdouble val,
		      guint64 flags, GBytes ** out, GError ** error);
};

gboolean st_http_bridge_payload_codec_configure (STHTTPBridgePayloadCodec *
						 self, xmlNodePtr node,
						 GError ** error);
gboolean st_http_bridge_payload_codec_decode (STHTTPBridgePayloadCodec * self,
					      const guint8 * buf, gsize len,
					      gdouble * val, guint64 * flags,
					      gboolean * flags_set,
					      GError ** error);
gboolean st_http_bridge_payload_codec_encode (STHTTPBridgePayloadCodec * self,
					      gdouble val, guint64 flags,
					      GBytes ** out, GError ** error);

G_END_DECLS

#endif /* STARTER_HTTP_BRIDGE_PAYLOAD_CODEC_H_INCLUDED */
