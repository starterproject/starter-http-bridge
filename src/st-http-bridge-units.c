/*
 * starter-http-bridge - units.c
 *
 * Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "st-http-bridge-units.h"

#include <stdlib.h>
#include <string.h>
#include <gio/gio.h>

gboolean
st_http_bridge_unit_parse (const gchar * text, STUnit * out, GError ** error)
{
  gchar *key;

  g_return_val_if_fail (out != NULL, FALSE);

  if (text == NULL || *text == '\0')
    {
      *out = ST_UNIT_NULL;
      return TRUE;
    }

  key = g_ascii_strdown (text, -1);
  g_strstrip (key);

  if (g_strcmp0 (key, "null") == 0 || *key == '\0')
    *out = ST_UNIT_NULL;
  else if (g_strcmp0 (key, "celsius") == 0)
    *out = ST_UNIT_CELSIUS;
  else if (g_strcmp0 (key, "percent") == 0)
    *out = ST_UNIT_PERCENT;
  else if (g_strcmp0 (key, "bar") == 0)
    *out = ST_UNIT_BAR;
  else if (g_strcmp0 (key, "onoff") == 0)
    *out = ST_UNIT_ONOFF;
  else if (g_strcmp0 (key, "enum") == 0)
    *out = ST_UNIT_ENUM;
  else if (g_strcmp0 (key, "v") == 0)
    *out = ST_UNIT_V;
  else if (g_strcmp0 (key, "w") == 0)
    *out = ST_UNIT_W;
  else if (g_strcmp0 (key, "var") == 0)
    *out = ST_UNIT_VAR;
  else if (g_strcmp0 (key, "kw") == 0)
    *out = ST_UNIT_KW;
  else if (g_strcmp0 (key, "wh") == 0)
    *out = ST_UNIT_WH;
  else if (g_strcmp0 (key, "kwh") == 0)
    *out = ST_UNIT_KWH;
  else if (g_strcmp0 (key, "seconds") == 0)
    *out = ST_UNIT_SECONDS;
  else if (g_strcmp0 (key, "minutes") == 0)
    *out = ST_UNIT_MINUTES;
  else if (g_strcmp0 (key, "hours") == 0)
    *out = ST_UNIT_HOURS;
  else
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "unknown unit `%s'", text);
      g_free (key);
      return FALSE;
    }

  g_free (key);
  return TRUE;
}

const gchar *
st_http_bridge_unit_to_string (STUnit unit)
{
  switch (unit)
    {
    case ST_UNIT_NULL:
      return "Null";
    case ST_UNIT_CELSIUS:
      return "Celsius";
    case ST_UNIT_PERCENT:
      return "Percent";
    case ST_UNIT_BAR:
      return "Bar";
    case ST_UNIT_ONOFF:
      return "OnOff";
    case ST_UNIT_ENUM:
      return "Enum";
    case ST_UNIT_V:
      return "V";
    case ST_UNIT_W:
      return "W";
    case ST_UNIT_VAR:
      return "VAR";
    case ST_UNIT_KW:
      return "kW";
    case ST_UNIT_WH:
      return "Wh";
    case ST_UNIT_KWH:
      return "kWh";
    case ST_UNIT_SECONDS:
      return "Seconds";
    case ST_UNIT_MINUTES:
      return "Minutes";
    case ST_UNIT_HOURS:
      return "Hours";
    default:
      return "Null";
    }
}

gboolean
st_http_bridge_flags_parse (const gchar * text, guint64 * out, GError ** error)
{
  gchar *copy;
  gchar **tokens;
  guint64 flags = ST_IO_FLAG_NULL;
  guint i;

  g_return_val_if_fail (out != NULL, FALSE);

  if (text == NULL || *text == '\0')
    {
      *out = ST_IO_FLAG_NULL;
      return TRUE;
    }

  /* Numeric (decimal or 0x…) */
  {
    gchar *end = NULL;
    unsigned long long v;

    v = g_ascii_strtoull (text, &end, 0);
    if (end != text && end != NULL && *end == '\0')
      {
	*out = (guint64) v;
	return TRUE;
      }
  }

  copy = g_strdup (text);
  tokens = g_strsplit (copy, ",", -1);
  g_free (copy);

  for (i = 0; tokens[i] != NULL; i++)
    {
      gchar *token;

      g_strstrip (tokens[i]);
      if (*tokens[i] == '\0')
	continue;

      token = g_ascii_strdown (tokens[i], -1);
      if (g_strcmp0 (token, "manual-override") == 0
	  || g_strcmp0 (token, "manual_override") == 0)
	flags |= ST_IO_FLAG_MANUAL_OVERRIDE;
      else if (g_strcmp0 (token, "no-history") == 0
	       || g_strcmp0 (token, "no_history") == 0)
	flags |= ST_IO_FLAG_NO_HISTORY;
      else if (g_strcmp0 (token, "usr1") == 0)
	flags |= ST_IO_FLAG_USR1;
      else if (g_strcmp0 (token, "usr2") == 0)
	flags |= ST_IO_FLAG_USR2;
      else if (g_strcmp0 (token, "usr3") == 0)
	flags |= ST_IO_FLAG_USR3;
      else if (g_strcmp0 (token, "usr4") == 0)
	flags |= ST_IO_FLAG_USR4;
      else
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "unknown flags token `%s'", tokens[i]);
	  g_free (token);
	  g_strfreev (tokens);
	  return FALSE;
	}
      g_free (token);
    }

  g_strfreev (tokens);
  *out = flags;
  return TRUE;
}
