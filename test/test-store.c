/*
 * starter-http-bridge - test-store.c
 *
 * Unit tests for STHTTPBridgeStore (SQLite persistence).
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <glib.h>
#include <glib/gstdio.h>
#include <gio/gio.h>

#include "st-http-bridge-store.h"

static void
test_store_roundtrip (void)
{
  gchar *tmpdir;
  gchar *db_path;
  STHTTPBridgeStore *store;
  GError *error = NULL;
  gdouble val = 0;
  guint64 flags = 0;

  tmpdir = g_dir_make_tmp ("hb-store-XXXXXX", &error);
  g_assert_no_error (error);
  db_path = g_build_filename (tmpdir, "io.db", NULL);

  store = st_http_bridge_store_open (db_path, &error);
  g_assert_no_error (error);
  g_assert_nonnull (store);

  g_assert_true (st_http_bridge_store_set (store, "Probe", 12.5, 0x4, &error));
  g_assert_no_error (error);

  g_assert_true (st_http_bridge_store_get (store, "Probe", &val, &flags, &error));
  g_assert_no_error (error);
  g_assert_cmpfloat (val, ==, 12.5);
  g_assert_cmpuint (flags, ==, 0x4);

  /* Upsert */
  g_assert_true (st_http_bridge_store_set (store, "Probe", 99.0, 1, &error));
  g_assert_no_error (error);
  g_assert_true (st_http_bridge_store_get (store, "Probe", &val, &flags, &error));
  g_assert_no_error (error);
  g_assert_cmpfloat (val, ==, 99.0);
  g_assert_cmpuint (flags, ==, 1);

  st_http_bridge_store_close (store);

  /* Re-open */
  store = st_http_bridge_store_open (db_path, &error);
  g_assert_no_error (error);
  g_assert_true (st_http_bridge_store_get (store, "Probe", &val, &flags, &error));
  g_assert_no_error (error);
  g_assert_cmpfloat (val, ==, 99.0);
  st_http_bridge_store_close (store);

  g_unlink (db_path);
  g_rmdir (tmpdir);
  g_free (db_path);
  g_free (tmpdir);
}

static void
test_store_missing (void)
{
  gchar *tmpdir;
  gchar *db_path;
  STHTTPBridgeStore *store;
  GError *error = NULL;
  gdouble val = 0;
  guint64 flags = 0;

  tmpdir = g_dir_make_tmp ("hb-store-miss-XXXXXX", &error);
  g_assert_no_error (error);
  db_path = g_build_filename (tmpdir, "io.db", NULL);

  store = st_http_bridge_store_open (db_path, &error);
  g_assert_no_error (error);
  g_assert_false (st_http_bridge_store_get (store, "NoSuch", &val, &flags, &error));
  g_assert_error (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND);
  g_clear_error (&error);
  st_http_bridge_store_close (store);

  g_unlink (db_path);
  g_rmdir (tmpdir);
  g_free (db_path);
  g_free (tmpdir);
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/store/roundtrip", test_store_roundtrip);
  g_test_add_func ("/store/missing", test_store_missing);
  return g_test_run ();
}
