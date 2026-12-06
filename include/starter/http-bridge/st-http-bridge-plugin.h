/*
 * starter-http-bridge - st-http-bridge-plugin.h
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

#ifndef STARTER_HTTP_BRIDGE_PLUGIN_H_INCLUDED
#define STARTER_HTTP_BRIDGE_PLUGIN_H_INCLUDED

#include <glib-object.h>

G_BEGIN_DECLS

typedef enum
{
  ST_HTTP_BRIDGE_PLUGIN_CATEGORY_PAYLOAD = 1,
  ST_HTTP_BRIDGE_PLUGIN_CATEGORY_SETUP = 2,
  ST_HTTP_BRIDGE_PLUGIN_CATEGORY_DISCOVERY = 3	/* reserved; unused in 0.1 */
} STHTTPBridgePluginCategory;

typedef struct _STHTTPBridgePluginInfo STHTTPBridgePluginInfo;

STHTTPBridgePluginInfo *st_http_bridge_plugin_info_new (const gchar * name,
							STHTTPBridgePluginCategory
							category,
							const gchar * version);
void st_http_bridge_plugin_info_unref (STHTTPBridgePluginInfo * info);
const gchar *st_http_bridge_plugin_info_get_name (const STHTTPBridgePluginInfo
						  * info);
STHTTPBridgePluginCategory
st_http_bridge_plugin_info_get_category (const STHTTPBridgePluginInfo * info);
const gchar *st_http_bridge_plugin_info_get_version (const
						     STHTTPBridgePluginInfo *
						     info);

typedef STHTTPBridgePluginInfo *(*STHTTPBridgePluginGetInfoFunc) (void);
typedef GObject *(*STHTTPBridgePluginCreateFunc) (void);

G_END_DECLS

#endif /* STARTER_HTTP_BRIDGE_PLUGIN_H_INCLUDED */
