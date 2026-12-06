/*
 * starter-http-bridge - st-http-bridge-plugin-loader.c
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

#include "st-http-bridge-plugin-loader.h"

#include <gio/gio.h>
#include <string.h>

typedef struct
{
  gchar *name;
  STHTTPBridgePluginCategory category;
  STHTTPBridgePluginCreateFunc create;
} BuiltinEntry;

STHTTPBridgePluginInfo *st_http_bridge_number_codec_get_info (void);
GObject *st_http_bridge_number_codec_create (void);
STHTTPBridgePluginInfo *st_http_bridge_json_path_codec_get_info (void);
GObject *st_http_bridge_json_path_codec_create (void);
STHTTPBridgePluginInfo *st_http_bridge_text_map_codec_get_info (void);
GObject *st_http_bridge_text_map_codec_create (void);

static GHashTable *builtins = NULL;

static void
builtin_free (gpointer p)
{
  BuiltinEntry *e = p;

  g_free (e->name);
  g_free (e);
}

static void
register_builtin (STHTTPBridgePluginGetInfoFunc get_info,
		  STHTTPBridgePluginCreateFunc create)
{
  STHTTPBridgePluginInfo *info;
  BuiltinEntry *e;

  info = get_info ();
  e = g_new0 (BuiltinEntry, 1);
  e->name = g_strdup (st_http_bridge_plugin_info_get_name (info));
  e->category = st_http_bridge_plugin_info_get_category (info);
  e->create = create;
  g_hash_table_insert (builtins, e->name, e);
  st_http_bridge_plugin_info_unref (info);
}

void
st_http_bridge_plugins_init_builtins (void)
{
  if (builtins != NULL)
    return;
  builtins =
    g_hash_table_new_full (g_str_hash, g_str_equal, NULL, builtin_free);
  register_builtin (st_http_bridge_number_codec_get_info,
		    st_http_bridge_number_codec_create);
  register_builtin (st_http_bridge_json_path_codec_get_info,
		    st_http_bridge_json_path_codec_create);
  register_builtin (st_http_bridge_text_map_codec_get_info,
		    st_http_bridge_text_map_codec_create);
}

void
st_http_bridge_plugins_shutdown (void)
{
  g_clear_pointer (&builtins, g_hash_table_unref);
}

GObject *
st_http_bridge_plugins_create (const gchar * name,
			       STHTTPBridgePluginCategory category,
			       GError ** error)
{
  BuiltinEntry *e;

  st_http_bridge_plugins_init_builtins ();
  e = g_hash_table_lookup (builtins, name);
  if (e == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
		   "unknown plugin `%s'", name);
      return NULL;
    }
  if (e->category != category)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "plugin `%s' has wrong category", name);
      return NULL;
    }
  return e->create ();
}
