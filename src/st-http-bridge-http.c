/*
 * starter-http-bridge - http.c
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

#include "st-http-bridge-http.h"
#include "st-http-bridge-units.h"

#include <string.h>
#include <json-glib/json-glib.h>
#include <libsoup/soup.h>
#include <gio/gio.h>
#include <starter/http-bridge/st-http-bridge-payload-codec.h>

#define LOGW(msg...) g_log ("http-bridge", G_LOG_LEVEL_WARNING, msg)

static STHTTPBridgePayloadCodec *
lookup_input_codec (STHTTPBridgeApp * app, STInput * in)
{
  if (app->input_codecs == NULL || in == NULL)
    return NULL;
  return g_hash_table_lookup (app->input_codecs, st_input_get_name (in));
}

static STHTTPBridgePayloadCodec *
lookup_output_codec (STHTTPBridgeApp * app, STOutput * out)
{
  if (app->output_codecs == NULL || out == NULL)
    return NULL;
  return g_hash_table_lookup (app->output_codecs, st_output_get_name (out));
}

/* Encode current val through codec; transfer-full bytes on success. */
static GBytes *
codec_encode_val (STHTTPBridgePayloadCodec * codec, gdouble val,
		  guint64 flags, GError ** error)
{
  GBytes *out = NULL;

  if (!st_http_bridge_payload_codec_encode (codec, val, flags, &out, error))
    return NULL;
  return out;
}

static gboolean
codec_decode_val (STHTTPBridgePayloadCodec * codec, const gchar * body,
		  gsize len, gdouble * val, guint64 * flags,
		  gboolean * flags_set, GError ** error)
{
  return st_http_bridge_payload_codec_decode (codec,
					      (const guint8 *) (body ? body :
							       ""),
					      len, val, flags, flags_set,
					      error);
}

gboolean
st_http_bridge_app_set_input_runtime (STHTTPBridgeApp * app, STInput * input,
			  gboolean set_val, gdouble val,
			  gboolean set_flags, guint64 flags, GError ** error)
{
  const gchar *name;
  gdouble cur_val;
  guint64 cur_flags;

  g_return_val_if_fail (app != NULL && input != NULL, FALSE);

  name = st_input_get_name (input);
  cur_val = st_input_get_val (input);
  cur_flags = st_input_get_flags (input);

  if (set_val)
    {
      if (!st_input_set_val (input, val, error))
	return FALSE;
      cur_val = st_input_get_val (input);
    }
  if (set_flags)
    {
      if (!st_input_set_flags (input, flags, error))
	return FALSE;
      cur_flags = st_input_get_flags (input);
    }

  if (!st_http_bridge_store_set (app->store, name, cur_val, cur_flags, error))
    return FALSE;

  return TRUE;
}

static void
add_io_object_input (JsonBuilder * b, STInput * in)
{
  json_builder_begin_object (b);
  json_builder_set_member_name (b, "name");
  json_builder_add_string_value (b, st_input_get_name (in));
  json_builder_set_member_name (b, "description");
  json_builder_add_string_value (b, st_input_get_description (in));
  json_builder_set_member_name (b, "unit");
  json_builder_add_string_value (b,
				 st_http_bridge_unit_to_string (st_input_get_unit (in)));
  json_builder_set_member_name (b, "min");
  json_builder_add_double_value (b, st_input_get_min (in));
  json_builder_set_member_name (b, "max");
  json_builder_add_double_value (b, st_input_get_max (in));
  json_builder_set_member_name (b, "step");
  json_builder_add_double_value (b, st_input_get_step (in));
  json_builder_set_member_name (b, "val");
  json_builder_add_double_value (b, st_input_get_val (in));
  json_builder_set_member_name (b, "flags");
  json_builder_add_int_value (b, (gint64) st_input_get_flags (in));
  json_builder_end_object (b);
}

static void
add_io_object_output (JsonBuilder * b, STOutput * out)
{
  json_builder_begin_object (b);
  json_builder_set_member_name (b, "name");
  json_builder_add_string_value (b, st_output_get_name (out));
  json_builder_set_member_name (b, "description");
  json_builder_add_string_value (b, st_output_get_description (out));
  json_builder_set_member_name (b, "unit");
  json_builder_add_string_value (b,
				 st_http_bridge_unit_to_string (st_output_get_unit
						    (out)));
  json_builder_set_member_name (b, "min");
  json_builder_add_double_value (b, st_output_get_min (out));
  json_builder_set_member_name (b, "max");
  json_builder_add_double_value (b, st_output_get_max (out));
  json_builder_set_member_name (b, "step");
  json_builder_add_double_value (b, st_output_get_step (out));
  json_builder_set_member_name (b, "val");
  json_builder_add_double_value (b, st_output_get_val (out));
  json_builder_set_member_name (b, "flags");
  json_builder_add_int_value (b, (gint64) st_output_get_flags (out));
  json_builder_end_object (b);
}

static gchar *
builder_to_text (JsonBuilder * b)
{
  JsonNode *root;
  JsonGenerator *gen;
  gchar *text;

  root = json_builder_get_root (b);
  gen = json_generator_new ();
  json_generator_set_root (gen, root);
  text = json_generator_to_data (gen, NULL);
  json_node_unref (root);
  g_object_unref (gen);
  return text;
}

static gchar *
json_io_all (STHTTPBridgeApp * app)
{
  JsonBuilder *b;
  gchar *text;
  guint i;

  b = json_builder_new ();
  json_builder_begin_object (b);

  json_builder_set_member_name (b, "inputs");
  json_builder_begin_object (b);
  for (i = 0; i < app->inputs->len; i++)
    {
      STInput *in = g_ptr_array_index (app->inputs, i);
      json_builder_set_member_name (b, st_input_get_name (in));
      add_io_object_input (b, in);
    }
  json_builder_end_object (b);

  json_builder_set_member_name (b, "outputs");
  json_builder_begin_object (b);
  for (i = 0; i < app->outputs->len; i++)
    {
      STOutput *out = g_ptr_array_index (app->outputs, i);
      json_builder_set_member_name (b, st_output_get_name (out));
      add_io_object_output (b, out);
    }
  json_builder_end_object (b);

  json_builder_end_object (b);
  text = builder_to_text (b);
  g_object_unref (b);
  return text;
}

static gchar *
json_inputs_map (STHTTPBridgeApp * app)
{
  JsonBuilder *b;
  gchar *text;
  guint i;

  b = json_builder_new ();
  json_builder_begin_object (b);
  for (i = 0; i < app->inputs->len; i++)
    {
      STInput *in = g_ptr_array_index (app->inputs, i);
      json_builder_set_member_name (b, st_input_get_name (in));
      add_io_object_input (b, in);
    }
  json_builder_end_object (b);
  text = builder_to_text (b);
  g_object_unref (b);
  return text;
}

static gchar *
json_outputs_map (STHTTPBridgeApp * app)
{
  JsonBuilder *b;
  gchar *text;
  guint i;

  b = json_builder_new ();
  json_builder_begin_object (b);
  for (i = 0; i < app->outputs->len; i++)
    {
      STOutput *out = g_ptr_array_index (app->outputs, i);
      json_builder_set_member_name (b, st_output_get_name (out));
      add_io_object_output (b, out);
    }
  json_builder_end_object (b);
  text = builder_to_text (b);
  g_object_unref (b);
  return text;
}

static gchar *
json_one_input (STInput * in)
{
  JsonBuilder *b;
  gchar *text;

  b = json_builder_new ();
  add_io_object_input (b, in);
  text = builder_to_text (b);
  g_object_unref (b);
  return text;
}

static gchar *
json_one_output (STOutput * out)
{
  JsonBuilder *b;
  gchar *text;

  b = json_builder_new ();
  add_io_object_output (b, out);
  text = builder_to_text (b);
  g_object_unref (b);
  return text;
}

static gchar *
node_to_text (JsonNode * node)
{
  JsonGenerator *gen;
  gchar *text;

  gen = json_generator_new ();
  json_generator_set_root (gen, node);
  text = json_generator_to_data (gen, NULL);
  g_object_unref (gen);
  return text;
}

static gchar *
json_scalar_string (const gchar * s)
{
  JsonNode *node;
  gchar *text;

  node = json_node_alloc ();
  json_node_init_string (node, s ? s : "");
  text = node_to_text (node);
  json_node_unref (node);
  return text;
}

static gchar *
json_scalar_double (gdouble v)
{
  JsonNode *node;
  gchar *text;

  node = json_node_alloc ();
  json_node_init_double (node, v);
  text = node_to_text (node);
  json_node_unref (node);
  return text;
}

static gchar *
json_scalar_int (gint64 v)
{
  JsonNode *node;
  gchar *text;

  node = json_node_alloc ();
  json_node_init_int (node, v);
  text = node_to_text (node);
  json_node_unref (node);
  return text;
}

static gchar *
json_error (const gchar * msg)
{
  JsonBuilder *b;
  gchar *text;

  b = json_builder_new ();
  json_builder_begin_object (b);
  json_builder_set_member_name (b, "error");
  json_builder_add_string_value (b, msg);
  json_builder_end_object (b);
  text = builder_to_text (b);
  g_object_unref (b);
  return text;
}

static gboolean
field_is_schema (const gchar * field)
{
  return g_strcmp0 (field, "name") == 0
    || g_strcmp0 (field, "description") == 0
    || g_strcmp0 (field, "unit") == 0
    || g_strcmp0 (field, "min") == 0
    || g_strcmp0 (field, "max") == 0 || g_strcmp0 (field, "step") == 0;
}

static gboolean
field_is_runtime (const gchar * field)
{
  return g_strcmp0 (field, "val") == 0 || g_strcmp0 (field, "flags") == 0;
}

static gchar *
get_input_field (STInput * in, const gchar * field)
{
  if (g_strcmp0 (field, "name") == 0)
    return json_scalar_string (st_input_get_name (in));
  if (g_strcmp0 (field, "description") == 0)
    return json_scalar_string (st_input_get_description (in));
  if (g_strcmp0 (field, "unit") == 0)
    return json_scalar_string (st_http_bridge_unit_to_string (st_input_get_unit (in)));
  if (g_strcmp0 (field, "min") == 0)
    return json_scalar_double (st_input_get_min (in));
  if (g_strcmp0 (field, "max") == 0)
    return json_scalar_double (st_input_get_max (in));
  if (g_strcmp0 (field, "step") == 0)
    return json_scalar_double (st_input_get_step (in));
  if (g_strcmp0 (field, "val") == 0)
    return json_scalar_double (st_input_get_val (in));
  if (g_strcmp0 (field, "flags") == 0)
    return json_scalar_int ((gint64) st_input_get_flags (in));
  return NULL;
}

static gchar *
get_output_field (STOutput * out, const gchar * field)
{
  if (g_strcmp0 (field, "name") == 0)
    return json_scalar_string (st_output_get_name (out));
  if (g_strcmp0 (field, "description") == 0)
    return json_scalar_string (st_output_get_description (out));
  if (g_strcmp0 (field, "unit") == 0)
    return json_scalar_string (st_http_bridge_unit_to_string (st_output_get_unit (out)));
  if (g_strcmp0 (field, "min") == 0)
    return json_scalar_double (st_output_get_min (out));
  if (g_strcmp0 (field, "max") == 0)
    return json_scalar_double (st_output_get_max (out));
  if (g_strcmp0 (field, "step") == 0)
    return json_scalar_double (st_output_get_step (out));
  if (g_strcmp0 (field, "val") == 0)
    return json_scalar_double (st_output_get_val (out));
  if (g_strcmp0 (field, "flags") == 0)
    return json_scalar_int ((gint64) st_output_get_flags (out));
  return NULL;
}

/* Parse body as raw JSON number, or object with key `key_name`. */
static gboolean
parse_number_body (const gchar * body, gsize len, const gchar * key_name,
		   gdouble * out, GError ** error)
{
  JsonParser *parser;
  JsonNode *root;
  gboolean ok = FALSE;

  parser = json_parser_new ();
  if (!json_parser_load_from_data (parser, body ? body : "", len, error))
    {
      g_object_unref (parser);
      return FALSE;
    }

  root = json_parser_get_root (parser);
  if (root == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "empty JSON");
      g_object_unref (parser);
      return FALSE;
    }

  if (JSON_NODE_HOLDS_VALUE (root))
    {
      *out = json_node_get_double (root);
      ok = TRUE;
    }
  else if (JSON_NODE_HOLDS_OBJECT (root))
    {
      JsonObject *obj = json_node_get_object (root);
      JsonNode *n = json_object_get_member (obj, key_name);

      if (n == NULL || !JSON_NODE_HOLDS_VALUE (n))
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "missing numeric `%s'", key_name);
	}
      else
	{
	  *out = json_node_get_double (n);
	  ok = TRUE;
	}
    }
  else
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "expected JSON number or object");
    }

  g_object_unref (parser);
  return ok;
}

static gboolean
parse_patch_body (const gchar * body, gsize len,
		  gboolean * set_val, gdouble * val,
		  gboolean * set_flags, guint64 * flags, GError ** error)
{
  JsonParser *parser;
  JsonObject *obj;
  GList *members;
  GList *l;

  *set_val = FALSE;
  *set_flags = FALSE;

  parser = json_parser_new ();
  if (!json_parser_load_from_data (parser, body ? body : "", len, error))
    {
      g_object_unref (parser);
      return FALSE;
    }

  if (!JSON_NODE_HOLDS_OBJECT (json_parser_get_root (parser)))
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "expected JSON object");
      g_object_unref (parser);
      return FALSE;
    }

  obj = json_node_get_object (json_parser_get_root (parser));
  members = json_object_get_members (obj);
  for (l = members; l != NULL; l = l->next)
    {
      const gchar *key = l->data;
      JsonNode *n = json_object_get_member (obj, key);

      if (g_strcmp0 (key, "val") == 0)
	{
	  if (!JSON_NODE_HOLDS_VALUE (n))
	    {
	      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
			   "`val' must be numeric");
	      g_list_free (members);
	      g_object_unref (parser);
	      return FALSE;
	    }
	  *set_val = TRUE;
	  *val = json_node_get_double (n);
	}
      else if (g_strcmp0 (key, "flags") == 0)
	{
	  if (!JSON_NODE_HOLDS_VALUE (n))
	    {
	      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
			   "`flags' must be numeric");
	      g_list_free (members);
	      g_object_unref (parser);
	      return FALSE;
	    }
	  *set_flags = TRUE;
	  *flags = (guint64) json_node_get_int (n);
	}
      else
	{
	  g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		       "unsupported field `%s' (only val/flags)", key);
	  g_list_free (members);
	  g_object_unref (parser);
	  return FALSE;
	}
    }
  g_list_free (members);
  g_object_unref (parser);

  if (!*set_val && !*set_flags)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA,
		   "object must include val and/or flags");
      return FALSE;
    }

  return TRUE;
}

static gboolean
st_http_bridge_api_token_enabled (STHTTPBridgeApp * app)
{
  return app != NULL && app->api_token != NULL && app->api_token[0] != '\0';
}

/* Authorization: Bearer <token> only (no query/URL, no custom headers). */
static gboolean
st_http_bridge_request_authorized (STHTTPBridgeApp * app, const gchar * authorization)
{
  const gchar *provided = NULL;

  if (!st_http_bridge_api_token_enabled (app))
    return TRUE;

  if (authorization != NULL
      && g_ascii_strncasecmp (authorization, "Bearer ", 7) == 0)
    {
      provided = authorization + 7;
      while (*provided == ' ')
	provided++;
    }

  if (provided == NULL || provided[0] == '\0')
    return FALSE;

  return g_strcmp0 (provided, app->api_token) == 0;
}

#ifdef HAVE_LIBSOUP_3

static void
set_json_response (SoupServerMessage * msg, guint status, const gchar * json)
{
  SoupMessageHeaders *headers =
    soup_server_message_get_response_headers (msg);

  soup_server_message_set_status (msg, status, NULL);
  soup_message_headers_replace (headers, "Content-Type", "application/json");
  soup_server_message_set_response (msg, "application/json",
				    SOUP_MEMORY_COPY,
				    json ? json : "{}",
				    json ? strlen (json) : 2);
}

static void
set_bytes_response (SoupServerMessage * msg, guint status, GBytes * bytes)
{
  SoupMessageHeaders *headers =
    soup_server_message_get_response_headers (msg);
  gsize len = 0;
  gconstpointer data = g_bytes_get_data (bytes, &len);

  soup_server_message_set_status (msg, status, NULL);
  soup_message_headers_replace (headers, "Content-Type",
				"text/plain; charset=utf-8");
  soup_server_message_set_response (msg, "text/plain; charset=utf-8",
				    SOUP_MEMORY_COPY,
				    data ? data : "", len);
}

static void
handle_request (SoupServer * server,
		SoupServerMessage * msg,
		const char *path, GHashTable * query, gpointer user_data)
{
  STHTTPBridgeApp *app = user_data;
  const char *method = soup_server_message_get_method (msg);
  SoupMessageBody *req_body;
  SoupMessageHeaders *req_headers;
  const gchar *body_data = NULL;
  gsize body_len = 0;
  gchar **parts;
  guint nparts;

  (void) server;

  req_body = soup_server_message_get_request_body (msg);
  if (req_body != NULL)
    {
      soup_message_body_flatten (req_body);
      body_data = req_body->data;
      body_len = req_body->length;
    }

  (void) query;

  req_headers = soup_server_message_get_request_headers (msg);
  if (!st_http_bridge_request_authorized (app,
			      soup_message_headers_get_one (req_headers,
							    "Authorization")))
    {
      gchar *err = json_error ("unauthorized");
      set_json_response (msg, 401, err);
      g_free (err);
      return;
    }

  if (g_strcmp0 (path, "/health") == 0 && g_strcmp0 (method, "GET") == 0)
    {
      set_json_response (msg, 200, "{\"status\":\"ok\"}");
      return;
    }

  if (g_strcmp0 (path, "/info") == 0 && g_strcmp0 (method, "GET") == 0)
    {
      JsonBuilder *b = json_builder_new ();
      gchar *text;

      json_builder_begin_object (b);
      json_builder_set_member_name (b, "service-name");
      json_builder_add_string_value (b, app->service_name);
      json_builder_set_member_name (b, "service-version");
      {
	gchar *ver = g_strdup_printf ("%u.%u.%u",
				      app->service_version.major,
				      app->service_version.minor,
				      app->service_version.micro);
	json_builder_add_string_value (b, ver);
	g_free (ver);
      }
      json_builder_end_object (b);
      text = builder_to_text (b);
      g_object_unref (b);
      set_json_response (msg, 200, text);
      g_free (text);
      return;
    }

  if (g_strcmp0 (path, "/io") == 0 && g_strcmp0 (method, "GET") == 0)
    {
      gchar *json = json_io_all (app);
      set_json_response (msg, 200, json);
      g_free (json);
      return;
    }

  /* Split path: "" / "input" / name / field */
  parts = g_strsplit (path, "/", -1);
  /* parts[0] is empty when path starts with / */
  nparts = 0;
  while (parts[nparts] != NULL)
    nparts++;

  if (nparts >= 2 && g_strcmp0 (parts[1], "input") == 0)
    {
      if (nparts == 2)
	{
	  if (g_strcmp0 (method, "GET") == 0)
	    {
	      gchar *json = json_inputs_map (app);
	      set_json_response (msg, 200, json);
	      g_free (json);
	    }
	  else
	    {
	      gchar *err = json_error ("method not allowed");
	      set_json_response (msg, 405, err);
	      g_free (err);
	    }
	  g_strfreev (parts);
	  return;
	}

      {
	const gchar *name = parts[2];
	STInput *in = g_hash_table_lookup (app->inputs_by_name, name);

	if (in == NULL)
	  {
	    gchar *err = json_error ("not found");
	    set_json_response (msg, 404, err);
	    g_free (err);
	    g_strfreev (parts);
	    return;
	  }

	if (nparts == 3)
	  {
	    if (g_strcmp0 (method, "GET") == 0)
	      {
		gchar *json = json_one_input (in);
		set_json_response (msg, 200, json);
		g_free (json);
	      }
	    else if (g_strcmp0 (method, "PUT") == 0
		     || g_strcmp0 (method, "POST") == 0)
	      {
		gboolean set_val = FALSE, set_flags = FALSE;
		gdouble val = 0;
		guint64 flags = 0;
		GError *error = NULL;
		gchar *json;

		if (!parse_patch_body (body_data, body_len,
				       &set_val, &val, &set_flags, &flags,
				       &error))
		  {
		    gchar *err =
		      json_error (error ? error->message : "bad body");
		    set_json_response (msg, 400, err);
		    g_free (err);
		    g_clear_error (&error);
		    g_strfreev (parts);
		    return;
		  }
		if (!st_http_bridge_app_set_input_runtime (app, in, set_val, val,
					       set_flags, flags, &error))
		  {
		    gchar *err =
		      json_error (error ? error->message : "write failed");
		    set_json_response (msg, 400, err);
		    g_free (err);
		    g_clear_error (&error);
		    g_strfreev (parts);
		    return;
		  }
		json = json_one_input (in);
		set_json_response (msg, 200, json);
		g_free (json);
	      }
	    else
	      {
		gchar *err = json_error ("method not allowed");
		set_json_response (msg, 405, err);
		g_free (err);
	      }
	    g_strfreev (parts);
	    return;
	  }

	if (nparts == 4)
	  {
	    const gchar *field = parts[3];

	    if (g_strcmp0 (method, "GET") == 0)
	      {
		STHTTPBridgePayloadCodec *codec =
		  (g_strcmp0 (field, "val") == 0) ?
		  lookup_input_codec (app, in) : NULL;
		if (codec != NULL)
		  {
		    GError *enc_err = NULL;
		    GBytes *bytes =
		      codec_encode_val (codec, st_input_get_val (in),
					st_input_get_flags (in), &enc_err);
		    if (bytes == NULL)
		      {
			gchar *err =
			  json_error (enc_err ? enc_err->
				      message : "encode failed");
			set_json_response (msg, 400, err);
			g_free (err);
			g_clear_error (&enc_err);
		      }
		    else
		      {
			set_bytes_response (msg, 200, bytes);
			g_bytes_unref (bytes);
		      }
		  }
		else
		  {
		    gchar *json = get_input_field (in, field);
		    if (json == NULL)
		      {
			gchar *err = json_error ("unknown field");
			set_json_response (msg, 404, err);
			g_free (err);
		      }
		    else
		      {
			set_json_response (msg, 200, json);
			g_free (json);
		      }
		  }
	      }
	    else if (g_strcmp0 (method, "PUT") == 0
		     || g_strcmp0 (method, "POST") == 0)
	      {
		if (field_is_schema (field) || (!field_is_runtime (field)))
		  {
		    gchar *err = json_error ("field not writable");
		    set_json_response (msg, 405, err);
		    g_free (err);
		  }
		else
		  {
		    gdouble num = 0;
		    GError *error = NULL;
		    gboolean ok;

		    STHTTPBridgePayloadCodec *codec =
		      (g_strcmp0 (field, "val") == 0) ?
		      lookup_input_codec (app, in) : NULL;
		    if (codec != NULL)
		      {
			gdouble val = 0;
			guint64 flags = 0;
			gboolean flags_set = FALSE;
			GBytes *out_bytes;

			if (!codec_decode_val
			    (codec, body_data, body_len, &val, &flags,
			     &flags_set, &error)
			    || !st_http_bridge_app_set_input_runtime (app, in, TRUE, val,
							  flags_set, flags,
							  &error))
			  {
			    gchar *err =
			      json_error (error ? error->
					  message : "bad request");
			    set_json_response (msg, 400, err);
			    g_free (err);
			    g_clear_error (&error);
			  }
			else
			  {
			    out_bytes =
			      codec_encode_val (codec,
						st_input_get_val (in),
						st_input_get_flags (in),
						&error);
			    if (out_bytes == NULL)
			      {
				gchar *err =
				  json_error (error ? error->
					      message : "encode failed");
				set_json_response (msg, 400, err);
				g_free (err);
				g_clear_error (&error);
			      }
			    else
			      {
				set_bytes_response (msg, 200, out_bytes);
				g_bytes_unref (out_bytes);
			      }
			  }
		      }
		    else
		      {
			ok =
			  parse_number_body (body_data, body_len, field,
					     &num, &error);
			if (!ok)
			  {
			    gchar *err =
			      json_error (error ? error->
					  message : "bad body");
			    set_json_response (msg, 400, err);
			    g_free (err);
			    g_clear_error (&error);
			  }
			else if (g_strcmp0 (field, "val") == 0)
			  {
			    if (!st_http_bridge_app_set_input_runtime
				(app, in, TRUE, num, FALSE, 0, &error))
			      {
				gchar *err =
				  json_error (error ? error->
					      message : "write failed");
				set_json_response (msg, 400, err);
				g_free (err);
				g_clear_error (&error);
			      }
			    else
			      {
				gchar *json = get_input_field (in, "val");
				set_json_response (msg, 200, json);
				g_free (json);
			      }
			  }
			else	/* flags */
			  {
			    if (!st_http_bridge_app_set_input_runtime
				(app, in, FALSE, 0, TRUE, (guint64) num,
				 &error))
			      {
				gchar *err =
				  json_error (error ? error->
					      message : "write failed");
				set_json_response (msg, 400, err);
				g_free (err);
				g_clear_error (&error);
			      }
			    else
			      {
				gchar *json = get_input_field (in, "flags");
				set_json_response (msg, 200, json);
				g_free (json);
			      }
			  }
		      }
		  }
	      }
	    else
	      {
		gchar *err = json_error ("method not allowed");
		set_json_response (msg, 405, err);
		g_free (err);
	      }
	    g_strfreev (parts);
	    return;
	  }
      }
    }

  if (nparts >= 2 && g_strcmp0 (parts[1], "output") == 0)
    {
      if (g_strcmp0 (method, "PUT") == 0 || g_strcmp0 (method, "POST") == 0)
	{
	  gchar *err = json_error ("outputs are read-only");
	  set_json_response (msg, 405, err);
	  g_free (err);
	  g_strfreev (parts);
	  return;
	}

      if (nparts == 2 && g_strcmp0 (method, "GET") == 0)
	{
	  gchar *json = json_outputs_map (app);
	  set_json_response (msg, 200, json);
	  g_free (json);
	  g_strfreev (parts);
	  return;
	}

      if (nparts >= 3 && g_strcmp0 (method, "GET") == 0)
	{
	  const gchar *name = parts[2];
	  STOutput *out = g_hash_table_lookup (app->outputs_by_name, name);

	  if (out == NULL)
	    {
	      gchar *err = json_error ("not found");
	      set_json_response (msg, 404, err);
	      g_free (err);
	    }
	  else if (nparts == 3)
	    {
	      gchar *json = json_one_output (out);
	      set_json_response (msg, 200, json);
	      g_free (json);
	    }
	  else if (nparts == 4)
	    {
	      STHTTPBridgePayloadCodec *codec =
		(g_strcmp0 (parts[3], "val") == 0) ?
		lookup_output_codec (app, out) : NULL;
	      if (codec != NULL)
		{
		  GError *enc_err = NULL;
		  GBytes *bytes =
		    codec_encode_val (codec, st_output_get_val (out),
				      st_output_get_flags (out), &enc_err);
		  if (bytes == NULL)
		    {
		      gchar *err =
			json_error (enc_err ? enc_err->
				    message : "encode failed");
		      set_json_response (msg, 400, err);
		      g_free (err);
		      g_clear_error (&enc_err);
		    }
		  else
		    {
		      set_bytes_response (msg, 200, bytes);
		      g_bytes_unref (bytes);
		    }
		}
	      else
		{
		  gchar *json = get_output_field (out, parts[3]);
		  if (json == NULL)
		    {
		      gchar *err = json_error ("unknown field");
		      set_json_response (msg, 404, err);
		      g_free (err);
		    }
		  else
		    {
		      set_json_response (msg, 200, json);
		      g_free (json);
		    }
		}
	    }
	  else
	    {
	      gchar *err = json_error ("not found");
	      set_json_response (msg, 404, err);
	      g_free (err);
	    }
	  g_strfreev (parts);
	  return;
	}
    }

  g_strfreev (parts);
  {
    gchar *err = json_error ("not found");
    set_json_response (msg, 404, err);
    g_free (err);
  }
}

gboolean
st_http_bridge_http_start (STHTTPBridgeApp * app, GError ** error)
{
  SoupServer *server;
  GSocketAddress *addr;
  GError *local_error = NULL;

  g_return_val_if_fail (app != NULL, FALSE);

  server = soup_server_new ("server-header", "starter-http-bridge", NULL);
  addr = g_inet_socket_address_new_from_string (app->http_address,
						app->http_port);
  if (addr == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_INVALID_ARGUMENT,
		   "invalid http-address/port");
      g_object_unref (server);
      return FALSE;
    }

  if (!soup_server_listen (server, addr, 0, &local_error))
    {
      g_propagate_error (error, local_error);
      g_object_unref (addr);
      g_object_unref (server);
      return FALSE;
    }
  g_object_unref (addr);

  soup_server_add_handler (server, NULL, handle_request, app, NULL);
  app->http = server;
  return TRUE;
}

void
st_http_bridge_http_stop (STHTTPBridgeApp * app)
{
  if (app == NULL || app->http == NULL)
    return;
  soup_server_disconnect (SOUP_SERVER (app->http));
  g_clear_object ((GObject **) & app->http);
}

#else /* libsoup-2.4 */

static void
set_json_response2 (SoupMessage * msg, guint status, const gchar * json)
{
  soup_message_set_status (msg, status);
  soup_message_set_response (msg, "application/json",
			     SOUP_MEMORY_COPY,
			     json ? json : "{}", json ? strlen (json) : 2);
}

static void
set_bytes_response2 (SoupMessage * msg, guint status, GBytes * bytes)
{
  gsize len = 0;
  gconstpointer data = g_bytes_get_data (bytes, &len);

  soup_message_set_status (msg, status);
  soup_message_set_response (msg, "text/plain; charset=utf-8",
			     SOUP_MEMORY_COPY,
			     data ? data : "", len);
}

/* Soup2 path: mirror soup3 handler via thin wrapper — keep behaviour in sync. */
static void
handle_request2 (SoupServer * server,
		 SoupMessage * msg,
		 const char *path,
		 GHashTable * query,
		 SoupClientContext * client, gpointer user_data)
{
  /* Re-use soup3 logic by adapting is too heavy; implement minimal parallel. */
  STHTTPBridgeApp *app = user_data;
  const char *method = msg->method;
  const gchar *body_data = msg->request_body ? msg->request_body->data : NULL;
  gsize body_len = msg->request_body ? msg->request_body->length : 0;
  gchar **parts;
  guint nparts;

  (void) server;
  (void) client;

  (void) query;

  if (!st_http_bridge_request_authorized (app,
			      soup_message_headers_get_one (msg->
							    request_headers,
							    "Authorization")))
    {
      gchar *err = json_error ("unauthorized");
      set_json_response2 (msg, 401, err);
      g_free (err);
      return;
    }

  if (g_strcmp0 (path, "/health") == 0 && msg->method == SOUP_METHOD_GET)
    {
      set_json_response2 (msg, 200, "{\"status\":\"ok\"}");
      return;
    }

  if (g_strcmp0 (path, "/info") == 0 && msg->method == SOUP_METHOD_GET)
    {
      JsonBuilder *b = json_builder_new ();
      gchar *text;
      gchar *ver;

      json_builder_begin_object (b);
      json_builder_set_member_name (b, "service-name");
      json_builder_add_string_value (b, app->service_name);
      json_builder_set_member_name (b, "service-version");
      ver = g_strdup_printf ("%u.%u.%u",
			     app->service_version.major,
			     app->service_version.minor,
			     app->service_version.micro);
      json_builder_add_string_value (b, ver);
      g_free (ver);
      json_builder_end_object (b);
      text = builder_to_text (b);
      g_object_unref (b);
      set_json_response2 (msg, 200, text);
      g_free (text);
      return;
    }
  if (g_strcmp0 (path, "/io") == 0 && msg->method == SOUP_METHOD_GET)
    {
      gchar *json = json_io_all (app);
      set_json_response2 (msg, 200, json);
      g_free (json);
      return;
    }

  parts = g_strsplit (path, "/", -1);
  nparts = 0;
  while (parts[nparts] != NULL)
    nparts++;

  if (nparts >= 2 && g_strcmp0 (parts[1], "input") == 0)
    {
      if (nparts == 2 && msg->method == SOUP_METHOD_GET)
	{
	  gchar *json = json_inputs_map (app);
	  set_json_response2 (msg, 200, json);
	  g_free (json);
	  g_strfreev (parts);
	  return;
	}
      if (nparts >= 3)
	{
	  STInput *in = g_hash_table_lookup (app->inputs_by_name, parts[2]);
	  if (in == NULL)
	    {
	      gchar *err = json_error ("not found");
	      set_json_response2 (msg, 404, err);
	      g_free (err);
	      g_strfreev (parts);
	      return;
	    }
	  if (nparts == 3 && msg->method == SOUP_METHOD_GET)
	    {
	      gchar *json = json_one_input (in);
	      set_json_response2 (msg, 200, json);
	      g_free (json);
	      g_strfreev (parts);
	      return;
	    }
	  if (nparts == 3
	      && (msg->method == SOUP_METHOD_PUT
		  || msg->method == SOUP_METHOD_POST))
	    {
	      gboolean set_val = FALSE, set_flags = FALSE;
	      gdouble val = 0;
	      guint64 flags = 0;
	      GError *error = NULL;
	      gchar *json;

	      if (!parse_patch_body (body_data, body_len, &set_val, &val,
				     &set_flags, &flags, &error)
		  || !st_http_bridge_app_set_input_runtime (app, in, set_val, val,
						set_flags, flags, &error))
		{
		  gchar *err =
		    json_error (error ? error->message : "bad request");
		  set_json_response2 (msg, 400, err);
		  g_free (err);
		  g_clear_error (&error);
		  g_strfreev (parts);
		  return;
		}
	      json = json_one_input (in);
	      set_json_response2 (msg, 200, json);
	      g_free (json);
	      g_strfreev (parts);
	      return;
	    }
	  if (nparts == 4 && msg->method == SOUP_METHOD_GET)
	    {
	      STHTTPBridgePayloadCodec *codec =
		(g_strcmp0 (parts[3], "val") == 0) ?
		lookup_input_codec (app, in) : NULL;
	      if (codec != NULL)
		{
		  GError *enc_err = NULL;
		  GBytes *bytes =
		    codec_encode_val (codec, st_input_get_val (in),
				      st_input_get_flags (in), &enc_err);
		  if (bytes == NULL)
		    {
		      gchar *err =
			json_error (enc_err ? enc_err->
				    message : "encode failed");
		      set_json_response2 (msg, 400, err);
		      g_free (err);
		      g_clear_error (&enc_err);
		    }
		  else
		    {
		      set_bytes_response2 (msg, 200, bytes);
		      g_bytes_unref (bytes);
		    }
		}
	      else
		{
		  gchar *json = get_input_field (in, parts[3]);
		  if (json == NULL)
		    {
		      gchar *err = json_error ("unknown field");
		      set_json_response2 (msg, 404, err);
		      g_free (err);
		    }
		  else
		    {
		      set_json_response2 (msg, 200, json);
		      g_free (json);
		    }
		}
	      g_strfreev (parts);
	      return;
	    }
	  if (nparts == 4
	      && (msg->method == SOUP_METHOD_PUT
		  || msg->method == SOUP_METHOD_POST))
	    {
	      if (!field_is_runtime (parts[3]))
		{
		  gchar *err = json_error ("field not writable");
		  set_json_response2 (msg, 405, err);
		  g_free (err);
		}
	      else
		{
		  STHTTPBridgePayloadCodec *codec =
		    (g_strcmp0 (parts[3], "val") == 0) ?
		    lookup_input_codec (app, in) : NULL;
		  gdouble num = 0;
		  GError *error = NULL;

		  if (codec != NULL)
		    {
		      gdouble val = 0;
		      guint64 flags = 0;
		      gboolean flags_set = FALSE;
		      GBytes *out_bytes;

		      if (!codec_decode_val
			  (codec, body_data, body_len, &val, &flags,
			   &flags_set, &error)
			  || !st_http_bridge_app_set_input_runtime (app, in,
								    TRUE, val,
								    flags_set,
								    flags,
								    &error))
			{
			  gchar *err =
			    json_error (error ? error->
					message : "bad request");
			  set_json_response2 (msg, 400, err);
			  g_free (err);
			  g_clear_error (&error);
			}
		      else
			{
			  out_bytes =
			    codec_encode_val (codec,
					      st_input_get_val (in),
					      st_input_get_flags (in),
					      &error);
			  if (out_bytes == NULL)
			    {
			      gchar *err =
				json_error (error ? error->
					    message : "encode failed");
			      set_json_response2 (msg, 400, err);
			      g_free (err);
			      g_clear_error (&error);
			    }
			  else
			    {
			      set_bytes_response2 (msg, 200, out_bytes);
			      g_bytes_unref (out_bytes);
			    }
			}
		    }
		  else if (!parse_number_body
			   (body_data, body_len, parts[3], &num, &error)
			   || !st_http_bridge_app_set_input_runtime (app, in,
								     g_strcmp0
								     (parts[3],
								      "val") ==
								     0, num,
								     g_strcmp0
								     (parts[3],
								      "flags")
								     == 0,
								     (guint64)
								     num,
								     &error))
		    {
		      gchar *err =
			json_error (error ? error->message : "bad request");
		      set_json_response2 (msg, 400, err);
		      g_free (err);
		      g_clear_error (&error);
		    }
		  else
		    {
		      gchar *json = get_input_field (in, parts[3]);
		      set_json_response2 (msg, 200, json);
		      g_free (json);
		    }
		}
	      g_strfreev (parts);
	      return;
	    }
	}
    }

  if (nparts >= 2 && g_strcmp0 (parts[1], "output") == 0)
    {
      if (msg->method == SOUP_METHOD_PUT || msg->method == SOUP_METHOD_POST)
	{
	  gchar *err = json_error ("outputs are read-only");
	  set_json_response2 (msg, 405, err);
	  g_free (err);
	  g_strfreev (parts);
	  return;
	}
      if (nparts == 2 && msg->method == SOUP_METHOD_GET)
	{
	  gchar *json = json_outputs_map (app);
	  set_json_response2 (msg, 200, json);
	  g_free (json);
	  g_strfreev (parts);
	  return;
	}
      if (nparts >= 3 && msg->method == SOUP_METHOD_GET)
	{
	  STOutput *out =
	    g_hash_table_lookup (app->outputs_by_name, parts[2]);
	  if (out == NULL)
	    {
	      gchar *err = json_error ("not found");
	      set_json_response2 (msg, 404, err);
	      g_free (err);
	    }
	  else if (nparts == 3)
	    {
	      gchar *json = json_one_output (out);
	      set_json_response2 (msg, 200, json);
	      g_free (json);
	    }
	  else if (nparts == 4)
	    {
	      STHTTPBridgePayloadCodec *codec =
		(g_strcmp0 (parts[3], "val") == 0) ?
		lookup_output_codec (app, out) : NULL;
	      if (codec != NULL)
		{
		  GError *enc_err = NULL;
		  GBytes *bytes =
		    codec_encode_val (codec, st_output_get_val (out),
				      st_output_get_flags (out), &enc_err);
		  if (bytes == NULL)
		    {
		      gchar *err =
			json_error (enc_err ? enc_err->
				    message : "encode failed");
		      set_json_response2 (msg, 400, err);
		      g_free (err);
		      g_clear_error (&enc_err);
		    }
		  else
		    {
		      set_bytes_response2 (msg, 200, bytes);
		      g_bytes_unref (bytes);
		    }
		}
	      else
		{
		  gchar *json = get_output_field (out, parts[3]);
		  if (json == NULL)
		    {
		      gchar *err = json_error ("unknown field");
		      set_json_response2 (msg, 404, err);
		      g_free (err);
		    }
		  else
		    {
		      set_json_response2 (msg, 200, json);
		      g_free (json);
		    }
		}
	    }
	  g_strfreev (parts);
	  return;
	}
    }

  (void) method;
  g_strfreev (parts);
  {
    gchar *err = json_error ("not found");
    set_json_response2 (msg, 404, err);
    g_free (err);
  }
}

gboolean
st_http_bridge_http_start (STHTTPBridgeApp * app, GError ** error)
{
  SoupAddress *addr;
  SoupServer *server;

  addr = soup_address_new (app->http_address, app->http_port);
  if (addr == NULL
      || soup_address_resolve_sync (addr, NULL) != SOUP_STATUS_OK)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "cannot resolve http-address");
      if (addr != NULL)
	g_object_unref (addr);
      return FALSE;
    }

  server = soup_server_new (SOUP_SERVER_INTERFACE, addr, NULL);
  g_object_unref (addr);
  if (server == NULL)
    {
      g_set_error (error, G_IO_ERROR, G_IO_ERROR_FAILED,
		   "soup_server_new failed");
      return FALSE;
    }

  soup_server_add_handler (server, NULL, handle_request2, app, NULL);
  soup_server_run_async (server);
  app->http = server;
  return TRUE;
}

void
st_http_bridge_http_stop (STHTTPBridgeApp * app)
{
  if (app == NULL || app->http == NULL)
    return;
  soup_server_quit (SOUP_SERVER (app->http));
  g_clear_object ((GObject **) & app->http);
}

#endif /* HAVE_LIBSOUP_3 */
