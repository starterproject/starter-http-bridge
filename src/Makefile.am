#
# starter-http-bridge - src/Makefile.am
#
# Copyright (C) 2026 Christian Brunello <brncrs@gmail.com>
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

AM_CPPFLAGS = -I$(top_srcdir)/include -I$(top_srcdir)/src -I$(builddir)

# File name uses hyphens (libst-http-bridge.so). Automake maps that to the
# make primary libst_http_bridge_la_* (underscores). Code/API stays
# st_http_bridge_ / STHTTPBridge / ST_HTTP_BRIDGE_.
lib_LTLIBRARIES = libst-http-bridge.la

libst_http_bridge_la_SOURCES = \
	st-http-bridge-app.h \
	st-http-bridge-store.c st-http-bridge-store.h \
	st-http-bridge-units.c st-http-bridge-units.h \
	st-http-bridge-plugin.c \
	st-http-bridge-payload-codec.c \
	st-http-bridge-plugin-loader.c st-http-bridge-plugin-loader.h \
	st-http-bridge-config.c st-http-bridge-config.h \
	st-http-bridge-http.c st-http-bridge-http.h \
	$(top_srcdir)/plugins/payload/number/st-http-bridge-number-codec.c \
	$(top_srcdir)/plugins/payload/json-path/st-http-bridge-json-path-codec.c \
	$(top_srcdir)/plugins/payload/text-map/st-http-bridge-text-map-codec.c

libst_http_bridge_la_CPPFLAGS = $(AM_CPPFLAGS) $(ST_HTTP_BRIDGE_CFLAGS)
libst_http_bridge_la_LIBADD = $(ST_HTTP_BRIDGE_LIBS)
libst_http_bridge_la_CFLAGS = $(AM_CFLAGS)
libst_http_bridge_la_LDFLAGS = -version-info 0:0:0

if HAVE_LIBSOUP_3
libst_http_bridge_la_CPPFLAGS += -DHAVE_LIBSOUP_3
endif

bin_PROGRAMS = starter-http-bridge

starter_http_bridge_SOURCES = st-http-bridge-main.c
starter_http_bridge_CPPFLAGS = $(AM_CPPFLAGS) $(ST_HTTP_BRIDGE_CFLAGS)
starter_http_bridge_LDADD = libst-http-bridge.la $(ST_HTTP_BRIDGE_LIBS)
starter_http_bridge_CFLAGS = $(AM_CFLAGS)

if HAVE_LIBSOUP_3
starter_http_bridge_CPPFLAGS += -DHAVE_LIBSOUP_3
endif

st_http_bridge_incdir = $(includedir)/starter/http-bridge
st_http_bridge_inc_HEADERS = \
	$(top_srcdir)/include/starter/http-bridge/st-http-bridge-plugin.h \
	$(top_srcdir)/include/starter/http-bridge/st-http-bridge-payload-codec.h
