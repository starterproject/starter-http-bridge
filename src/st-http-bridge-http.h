/*
 * starter-http-bridge - http.h
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef ST_HTTP_BRIDGE_HTTP_H_INCLUDED
#define ST_HTTP_BRIDGE_HTTP_H_INCLUDED

#include "st-http-bridge-app.h"

G_BEGIN_DECLS gboolean st_http_bridge_http_start (STHTTPBridgeApp * app, GError ** error);
void st_http_bridge_http_stop (STHTTPBridgeApp * app);

/* Persist + apply val/flags on an input (used by REST). */
gboolean st_http_bridge_app_set_input_runtime (STHTTPBridgeApp * app, STInput * input,
				   gboolean set_val, gdouble val,
				   gboolean set_flags, guint64 flags,
				   GError ** error);

G_END_DECLS
#endif /* ST_HTTP_BRIDGE_HTTP_H_INCLUDED */
