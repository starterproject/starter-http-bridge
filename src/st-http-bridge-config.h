/*
 * starter-http-bridge - st-http-bridge-config.h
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

#ifndef ST_HTTP_BRIDGE_CONFIG_H_INCLUDED
#define ST_HTTP_BRIDGE_CONFIG_H_INCLUDED

#include "st-http-bridge-app.h"

G_BEGIN_DECLS

gboolean st_http_bridge_config_load (STHTTPBridgeApp * app, const gchar * path, GError ** error);

G_END_DECLS

#endif /* ST_HTTP_BRIDGE_CONFIG_H_INCLUDED */
