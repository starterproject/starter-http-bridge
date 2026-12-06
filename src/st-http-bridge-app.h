/*
 * starter-http-bridge - st-http-bridge-app.h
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

#ifndef ST_HTTP_BRIDGE_APP_H_INCLUDED
#define ST_HTTP_BRIDGE_APP_H_INCLUDED

#include <glib.h>
#include <starter/input.h>
#include <starter/output.h>
#include <starter/server.h>
#include <starter/mdns.h>
#include <starter/version.h>
#include <starter/http-bridge/st-http-bridge-payload-codec.h>

#include "st-http-bridge-store.h"

G_BEGIN_DECLS

typedef struct STHTTPBridgeApp
{
  gchar *config_path;
  gchar *service_name;
  STVersion service_version;
  gchar *http_address;
  guint http_port;
  gchar *db_path;
  gchar *api_token;		/* optional; NULL/empty = no HTTP auth */
  /* CLI/env; NULL = unset (main applies default); "" = disable */
  gchar *config_preprocessor;

  GPtrArray *inputs;		/* STInput* (owned) */
  GPtrArray *outputs;		/* STOutput* (owned) */
  GHashTable *inputs_by_name;	/* name -> STInput* (unowned) */
  GHashTable *outputs_by_name;	/* name -> STOutput* (unowned) */
  /* Optional payload codecs for /…/val wire bodies (owned GObject*). */
  GHashTable *input_codecs;	/* name -> STHTTPBridgePayloadCodec* */
  GHashTable *output_codecs;	/* name -> STHTTPBridgePayloadCodec* */

  STHTTPBridgeStore *store;
  STServer *server;
  STMDNS *mdns;
  gpointer http;		/* SoupServer* */
  GMainLoop *loop;
} STHTTPBridgeApp;

G_END_DECLS

#endif /* ST_HTTP_BRIDGE_APP_H_INCLUDED */
