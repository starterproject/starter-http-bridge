#
# starter-http-bridge - test/Makefile.am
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

AM_CPPFLAGS = -I$(top_srcdir)/include -I$(top_srcdir)/src -I$(top_builddir)/src \
	-DSRCDIR=\"$(abs_top_srcdir)\"
AM_CFLAGS = $(ST_HTTP_BRIDGE_CFLAGS)

check_PROGRAMS = test-units test-store test-config
TESTS = $(check_PROGRAMS)
TESTS_ENVIRONMENT = LANG=C LC_ALL=C

test_units_SOURCES = test-units.c
test_units_LDADD = $(top_builddir)/src/libst-http-bridge.la $(ST_HTTP_BRIDGE_LIBS)

test_store_SOURCES = test-store.c
test_store_LDADD = $(top_builddir)/src/libst-http-bridge.la $(ST_HTTP_BRIDGE_LIBS)

test_config_SOURCES = test-config.c
test_config_LDADD = $(top_builddir)/src/libst-http-bridge.la $(ST_HTTP_BRIDGE_LIBS)
