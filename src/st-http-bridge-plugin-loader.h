/*
 * starter-http-bridge - st-http-bridge-plugin-loader.h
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

#ifndef ST_HTTP_BRIDGE_PLUGIN_LOADER_H_INCLUDED
#define ST_HTTP_BRIDGE_PLUGIN_LOADER_H_INCLUDED

#include <glib-object.h>
#include <starter/http-bridge/st-http-bridge-plugin.h>

G_BEGIN_DECLS

void st_http_bridge_plugins_init_builtins (void);
void st_http_bridge_plugins_shutdown (void);
GObject *st_http_bridge_plugins_create (const gchar * name,
					STHTTPBridgePluginCategory category,
					GError ** error);

G_END_DECLS

#endif /* ST_HTTP_BRIDGE_PLUGIN_LOADER_H_INCLUDED */
