/*
 * starter-http-bridge - st-http-bridge-plugin.c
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

#include <starter/http-bridge/st-http-bridge-plugin.h>
#include <gio/gio.h>

struct _STHTTPBridgePluginInfo
{
  gchar *name;
  STHTTPBridgePluginCategory category;
  gchar *version;
  gint ref;
};

STHTTPBridgePluginInfo *
st_http_bridge_plugin_info_new (const gchar * name, STHTTPBridgePluginCategory category,
		      const gchar * version)
{
  STHTTPBridgePluginInfo *info;

  g_return_val_if_fail (name != NULL, NULL);
  info = g_new0 (STHTTPBridgePluginInfo, 1);
  info->name = g_strdup (name);
  info->category = category;
  info->version = g_strdup (version != NULL ? version : "0.1.0");
  info->ref = 1;
  return info;
}

void
st_http_bridge_plugin_info_unref (STHTTPBridgePluginInfo * info)
{
  if (info == NULL)
    return;
  if (--info->ref > 0)
    return;
  g_free (info->name);
  g_free (info->version);
  g_free (info);
}

const gchar *
st_http_bridge_plugin_info_get_name (const STHTTPBridgePluginInfo * info)
{
  return info != NULL ? info->name : NULL;
}

STHTTPBridgePluginCategory
st_http_bridge_plugin_info_get_category (const STHTTPBridgePluginInfo * info)
{
  return info != NULL ? info->category : 0;
}

const gchar *
st_http_bridge_plugin_info_get_version (const STHTTPBridgePluginInfo * info)
{
  return info != NULL ? info->version : NULL;
}
