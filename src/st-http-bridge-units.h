/*
 * starter-http-bridge - units.h
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef ST_HTTP_BRIDGE_UNITS_H_INCLUDED
#define ST_HTTP_BRIDGE_UNITS_H_INCLUDED

#include <glib.h>
#include <starter/defs.h>

G_BEGIN_DECLS
  gboolean st_http_bridge_unit_parse (const gchar * text, STUnit * out, GError ** error);
const gchar *st_http_bridge_unit_to_string (STUnit unit);

gboolean st_http_bridge_flags_parse (const gchar * text, guint64 * out, GError ** error);

G_END_DECLS
#endif /* ST_HTTP_BRIDGE_UNITS_H_INCLUDED */
