/*
 * starter-http-bridge - store.c
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "st-http-bridge-store.h"

#include <errno.h>
#include <string.h>
#include <sqlite3.h>
#include <gio/gio.h>

struct STHTTPBridgeStore
{
  sqlite3 *db;
  gchar *path;
};

static gboolean
ensure_parent_dir (const gchar * path, GError ** error)
{
  gchar *dir;
  gint rc;

  dir = g_path_get_dirname (path);
  if (dir == NULL || g_strcmp0 (dir, ".") == 0)
    {
      g_free (dir);
      return TRUE;
    }

  rc = g_mkdir_with_parents (dir, 0755);
  g_free (dir);
  if (rc != 0)
    {
      g_set_error (error, G_IO_ERROR, g_io_error_from_errno (errno),
		   "cannot create directory for `%s': %s",
		   path, g_strerror (errno));
      return FALSE;
    }

  return TRUE;
}

static gboolean
exec_sql (STHTTPBridgeStore * store, const gchar * sql, GError ** error)
{
  char *errmsg = NULL;
  int rc;

  rc = sqlite3_exec (store->db, sql, NULL, NULL, &errmsg);
  if (rc != SQLITE_OK)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "sqlite: %s",
		   errmsg ? errmsg : sqlite3_errmsg (store->db));
      sqlite3_free (errmsg);
      return FALSE;
    }

  return TRUE;
}

STHTTPBridgeStore *
st_http_bridge_store_open (const gchar * path, GError ** error)
{
  STHTTPBridgeStore *store;
  int rc;

  g_return_val_if_fail (path != NULL, NULL);

  if (!ensure_parent_dir (path, error))
    return NULL;

  store = g_new0 (STHTTPBridgeStore, 1);
  store->path = g_strdup (path);

  rc = sqlite3_open (path, &store->db);
  if (rc != SQLITE_OK)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "cannot open sqlite db `%s': %s", path,
		   store->db ? sqlite3_errmsg (store->db) : "unknown error");
      st_http_bridge_store_close (store);
      return NULL;
    }

  if (!exec_sql (store,
		 "CREATE TABLE IF NOT EXISTS io ("
		 "  name TEXT PRIMARY KEY NOT NULL,"
		 "  val REAL NOT NULL,"
		 "  flags INTEGER NOT NULL" ");", error))
    {
      st_http_bridge_store_close (store);
      return NULL;
    }

  return store;
}

void
st_http_bridge_store_close (STHTTPBridgeStore * store)
{
  if (store == NULL)
    return;
  if (store->db != NULL)
    sqlite3_close (store->db);
  g_free (store->path);
  g_free (store);
}

gboolean
st_http_bridge_store_get (STHTTPBridgeStore * store, const gchar * name,
	      gdouble * val, guint64 * flags, GError ** error)
{
  sqlite3_stmt *stmt = NULL;
  int rc;
  gboolean found = FALSE;

  g_return_val_if_fail (store != NULL, FALSE);
  g_return_val_if_fail (name != NULL, FALSE);

  rc = sqlite3_prepare_v2 (store->db,
			   "SELECT val, flags FROM io WHERE name = ?1;",
			   -1, &stmt, NULL);
  if (rc != SQLITE_OK)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "sqlite prepare: %s", sqlite3_errmsg (store->db));
      return FALSE;
    }

  sqlite3_bind_text (stmt, 1, name, -1, SQLITE_TRANSIENT);
  rc = sqlite3_step (stmt);
  if (rc == SQLITE_ROW)
    {
      if (val != NULL)
	*val = sqlite3_column_double (stmt, 0);
      if (flags != NULL)
	*flags = (guint64) sqlite3_column_int64 (stmt, 1);
      found = TRUE;
    }
  else if (rc != SQLITE_DONE)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "sqlite step: %s", sqlite3_errmsg (store->db));
      sqlite3_finalize (stmt);
      return FALSE;
    }

  sqlite3_finalize (stmt);

  if (!found)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
		   "no persisted value for `%s'", name);
      return FALSE;
    }

  return TRUE;
}

gboolean
st_http_bridge_store_set (STHTTPBridgeStore * store, const gchar * name,
	      gdouble val, guint64 flags, GError ** error)
{
  sqlite3_stmt *stmt = NULL;
  int rc;

  g_return_val_if_fail (store != NULL, FALSE);
  g_return_val_if_fail (name != NULL, FALSE);

  rc = sqlite3_prepare_v2 (store->db,
			   "INSERT INTO io(name, val, flags) VALUES(?1, ?2, ?3) "
			   "ON CONFLICT(name) DO UPDATE SET val=excluded.val, "
			   "flags=excluded.flags;", -1, &stmt, NULL);
  if (rc != SQLITE_OK)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "sqlite prepare: %s", sqlite3_errmsg (store->db));
      return FALSE;
    }

  sqlite3_bind_text (stmt, 1, name, -1, SQLITE_TRANSIENT);
  sqlite3_bind_double (stmt, 2, val);
  sqlite3_bind_int64 (stmt, 3, (sqlite3_int64) flags);

  rc = sqlite3_step (stmt);
  sqlite3_finalize (stmt);
  if (rc != SQLITE_DONE)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "sqlite write: %s", sqlite3_errmsg (store->db));
      return FALSE;
    }

  return TRUE;
}
