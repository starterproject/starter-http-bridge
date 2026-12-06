/*
 * starter-http-bridge - test-units.c
 *
 * Unit tests for st_http_bridge_unit_parse / st_http_bridge_flags_parse / st_http_bridge_unit_to_string.
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <glib.h>
#include <gio/gio.h>
#include <starter/defs.h>

#include "st-http-bridge-units.h"

static void
test_unit_roundtrip (void)
{
  STUnit u = ST_UNIT_NULL;
  GError *error = NULL;

  g_assert_true (st_http_bridge_unit_parse ("Celsius", &u, &error));
  g_assert_no_error (error);
  g_assert_cmpint (u, ==, ST_UNIT_CELSIUS);
  g_assert_cmpstr (st_http_bridge_unit_to_string (u), ==, "Celsius");

  g_assert_true (st_http_bridge_unit_parse ("onoff", &u, &error));
  g_assert_no_error (error);
  g_assert_cmpint (u, ==, ST_UNIT_ONOFF);

  g_assert_true (st_http_bridge_unit_parse ("", &u, &error));
  g_assert_no_error (error);
  g_assert_cmpint (u, ==, ST_UNIT_NULL);
}

static void
test_unit_unknown (void)
{
  STUnit u = ST_UNIT_NULL;
  GError *error = NULL;

  g_assert_false (st_http_bridge_unit_parse ("not-a-unit", &u, &error));
  g_assert_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA);
  g_clear_error (&error);
}

static void
test_flags_numeric (void)
{
  guint64 flags = 0;
  GError *error = NULL;

  g_assert_true (st_http_bridge_flags_parse ("0", &flags, &error));
  g_assert_no_error (error);
  g_assert_cmpuint (flags, ==, 0);

  g_assert_true (st_http_bridge_flags_parse ("0x1", &flags, &error));
  g_assert_no_error (error);
  g_assert_cmpuint (flags, ==, ST_IO_FLAG_MANUAL_OVERRIDE);
}

static void
test_flags_tokens (void)
{
  guint64 flags = 0;
  GError *error = NULL;

  g_assert_true (st_http_bridge_flags_parse ("manual-override,no-history,usr1",
				 &flags, &error));
  g_assert_no_error (error);
  g_assert_cmpuint (flags & ST_IO_FLAG_MANUAL_OVERRIDE, !=, 0);
  g_assert_cmpuint (flags & ST_IO_FLAG_NO_HISTORY, !=, 0);
  g_assert_cmpuint (flags & ST_IO_FLAG_USR1, !=, 0);
}

static void
test_flags_unknown (void)
{
  guint64 flags = 0;
  GError *error = NULL;

  g_assert_false (st_http_bridge_flags_parse ("bogus-flag", &flags, &error));
  g_assert_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA);
  g_clear_error (&error);
}

int
main (int argc, char **argv)
{
  g_test_init (&argc, &argv, NULL);
  g_test_add_func ("/units/roundtrip", test_unit_roundtrip);
  g_test_add_func ("/units/unknown", test_unit_unknown);
  g_test_add_func ("/flags/numeric", test_flags_numeric);
  g_test_add_func ("/flags/tokens", test_flags_tokens);
  g_test_add_func ("/flags/unknown", test_flags_unknown);
  return g_test_run ();
}
