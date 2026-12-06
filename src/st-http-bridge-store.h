/*
 * starter-http-bridge - store.h
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef ST_HTTP_BRIDGE_STORE_H_INCLUDED
#define ST_HTTP_BRIDGE_STORE_H_INCLUDED

#include <glib.h>

G_BEGIN_DECLS typedef struct STHTTPBridgeStore STHTTPBridgeStore;

STHTTPBridgeStore *st_http_bridge_store_open (const gchar * path, GError ** error);
void st_http_bridge_store_close (STHTTPBridgeStore * store);

gboolean st_http_bridge_store_get (STHTTPBridgeStore * store, const gchar * name,
		       gdouble * val, guint64 * flags, GError ** error);
gboolean st_http_bridge_store_set (STHTTPBridgeStore * store, const gchar * name,
		       gdouble val, guint64 flags, GError ** error);

G_END_DECLS
#endif /* ST_HTTP_BRIDGE_STORE_H_INCLUDED */
