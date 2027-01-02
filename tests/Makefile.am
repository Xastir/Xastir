# Makefile.am for Xastir tests
# Autotest-based test suite for interface helper functions

TESTSUITE = $(srcdir)/testsuite
AUTOTEST = $(AUTOM4TE) --language=autotest

TESTSUITE_AT = testsuite.at interface_helpers_tests.at interface_encoders_tests.at output_my_aprs_data_tests.at output_my_data_tests.at db_tests.at object_utils_tests.at util_tests.at objects_tests.at log_utils_tests.at cad_objects_tests.at alert_tests.at dialog_place_tests.at string_assembly_tests.at festival_escape_tests.at location_gui_tests.at x_spider_utils_tests.at

if HAVE_NOMINATIM
TESTSUITE_AT += nominatim_tests.at
endif

EXTRA_DIST = $(TESTSUITE_AT) $(TESTSUITE) package.m4 atlocal.in nominatim_tests.at

# Test programs
check_PROGRAMS = test_interface_encoders test_interface_helpers test_output_my_aprs_data test_output_my_data test_db test_object_utils test_util test_objects test_log_utils test_cad_objects test_alert test_dialog_place test_string_assembly test_festival_escape test_location_gui test_x_spider_utils

# Conditionally add nominatim test program
if HAVE_NOMINATIM
check_PROGRAMS += test_nominatim
endif

test_db_SOURCES = test_db.c test_db_stubs.c $(top_srcdir)/src/db.c \
      $(top_srcdir)/src/encoding.c $(top_srcdir)/src/string_assembly_utils.c
test_db_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)
#test_db_LDADD = -L$(top_builddir)/src/rtree -lrtree


test_object_utils_SOURCES = test_object_utils.c test_object_utils_stubs.c $(top_srcdir)/src/object_utils.c
test_object_utils_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

# interface.c transmit-path regression tests.
#
# These link the REAL interface.c, util.c and ambiguity_utils.c; only the
# GUI/database/log/x_spider boundary is stubbed (interface_harness.c).
# util.c is built into its own library with sec_now() renamed so the
# harness can supply a fixed clock for exact timestamp assertions.
check_LIBRARIES = libtest_xutil.a
libtest_xutil_a_SOURCES = $(top_srcdir)/src/util.c $(top_srcdir)/src/ambiguity_utils.c
libtest_xutil_a_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir) \
      -Dsec_now=util_sec_now

INTERFACE_TEST_SOURCES = interface_harness.c interface_harness.h aprs_wire.c aprs_wire.h \
      $(top_srcdir)/src/interface.c \
      $(top_srcdir)/src/string_assembly_utils.c
INTERFACE_TEST_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)
INTERFACE_TEST_LDADD = libtest_xutil.a $(PTHREAD_LIBS)

test_interface_encoders_SOURCES = test_interface_encoders.c $(INTERFACE_TEST_SOURCES)
test_interface_encoders_CPPFLAGS = $(INTERFACE_TEST_CPPFLAGS)
test_interface_encoders_LDADD = $(INTERFACE_TEST_LDADD)

test_interface_helpers_SOURCES = test_interface_helpers.c $(INTERFACE_TEST_SOURCES)
test_interface_helpers_CPPFLAGS = $(INTERFACE_TEST_CPPFLAGS)
test_interface_helpers_LDADD = $(INTERFACE_TEST_LDADD)

test_output_my_aprs_data_SOURCES = test_output_my_aprs_data.c $(INTERFACE_TEST_SOURCES)
test_output_my_aprs_data_CPPFLAGS = $(INTERFACE_TEST_CPPFLAGS)
test_output_my_aprs_data_LDADD = $(INTERFACE_TEST_LDADD)

test_output_my_data_SOURCES = test_output_my_data.c $(INTERFACE_TEST_SOURCES)
test_output_my_data_CPPFLAGS = $(INTERFACE_TEST_CPPFLAGS)
test_output_my_data_LDADD = $(INTERFACE_TEST_LDADD)

test_util_SOURCES = test_util.c test_util_stubs.c $(top_srcdir)/src/util.c $(top_srcdir)/src/path_utils.c
test_util_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

test_objects_SOURCES = test_objects.c test_objects_stubs.c $(top_srcdir)/src/objects.c \
      $(top_srcdir)/src/util.c $(top_srcdir)/src/object_utils.c \
      $(top_srcdir)/src/db.c $(top_srcdir)/src/encoding.c \
      $(top_srcdir)/src/string_assembly_utils.c
test_objects_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

# test_location_gui.c includes the real location_gui.c.  The rest is what
# test_objects links, so that its stubs can be shared.
test_location_gui_SOURCES = test_location_gui.c test_objects_stubs.c $(top_srcdir)/src/objects.c $(top_srcdir)/src/util.c $(top_srcdir)/src/object_utils.c $(top_srcdir)/src/db.c $(top_srcdir)/src/encoding.c      $(top_srcdir)/src/string_assembly_utils.c
test_location_gui_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

test_x_spider_utils_SOURCES = test_x_spider_utils.c $(top_srcdir)/src/x_spider_utils.c
test_x_spider_utils_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

test_log_utils_SOURCES = test_log_utils.c test_log_utils_stubs.c $(top_srcdir)/src/log_utils.c $(top_srcdir)/src/util.c
test_log_utils_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

test_cad_objects_SOURCES = test_cad_objects.c test_cad_objects_stubs.c $(top_srcdir)/src/cad_objects.c $(top_srcdir)/src/util.c
test_cad_objects_SOURCES += $(top_srcdir)/src/string_assembly_utils.c
test_cad_objects_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

# dialog_place_utils.c is pure math (no X server, no stubs needed).
test_dialog_place_SOURCES = test_dialog_place.c $(top_srcdir)/src/dialog_place_utils.c
test_dialog_place_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

test_string_assembly_SOURCES = test_string_assembly.c \
      $(top_srcdir)/src/string_assembly_utils.c $(top_srcdir)/src/snprintf.c
test_string_assembly_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

test_festival_escape_SOURCES = test_festival_escape.c $(top_srcdir)/src/festival_escape.c
test_festival_escape_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir)

test_alert_SOURCES = test_alert.c test_alert_stubs.c $(top_srcdir)/src/alert.c \
      $(top_srcdir)/src/hashtable.c $(top_srcdir)/src/hashtable_itr.c $(top_srcdir)/src/util.c \
      $(top_srcdir)/src/snprintf.c $(top_srcdir)/src/string_assembly_utils.c
# The alert and utility code use time() directly as well as through sec_now().
test_alert_CPPFLAGS = $(CPPFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir) \
      -Dtime=alert_test_time -DALERT_UNIT_TEST

# Nominatim tests (conditional on HAVE_NOMINATIM)
if HAVE_NOMINATIM
test_nominatim_SOURCES = test_nominatim.c test_nominatim_stubs.c $(top_srcdir)/src/nominatim.c
test_nominatim_CPPFLAGS = $(CPPFLAGS) $(LIBCURL_CFLAGS) $(CJSON_CFLAGS) -I$(top_srcdir) -I$(top_srcdir)/src -I$(top_builddir) -DNOMINATIM_UNIT_TEST
test_nominatim_LDADD = $(LIBCURL_LIBS) $(CJSON_LIBS) -lpthread
endif

# Run tests
check-local: atconfig atlocal $(TESTSUITE)
	$(SHELL) '$(TESTSUITE)' $(TESTSUITEFLAGS)

# Install check
installcheck-local: atconfig atlocal $(TESTSUITE)
	$(SHELL) '$(TESTSUITE)' AUTOTEST_PATH='$(bindir)' $(TESTSUITEFLAGS)

# Clean test artifacts
clean-local:
	test ! -f '$(TESTSUITE)' || $(SHELL) '$(TESTSUITE)' --clean
	rm -rf testsuite.dir

# Convenience targets
check-unit: check-local

AUTOM4TE = autom4te

# Generate testsuite
$(TESTSUITE): $(TESTSUITE_AT) package.m4
	$(AUTOTEST) -I '$(srcdir)' -o $@.tmp $@.at
	mv $@.tmp $@

# Generate atconfig
atconfig: $(top_builddir)/config.status
	cd $(top_builddir) && $(SHELL) ./config.status tests/$@

# Generate package.m4
package.m4: $(top_srcdir)/configure.ac
	{ \
	  echo '# Signature of the current package.'; \
	  echo 'm4_define([AT_PACKAGE_NAME],      [@PACKAGE_NAME@])'; \
	  echo 'm4_define([AT_PACKAGE_TARNAME],   [@PACKAGE_TARNAME@])'; \
	  echo 'm4_define([AT_PACKAGE_VERSION],   [@PACKAGE_VERSION@])'; \
	  echo 'm4_define([AT_PACKAGE_STRING],    [@PACKAGE_STRING@])'; \
	  echo 'm4_define([AT_PACKAGE_BUGREPORT], [@PACKAGE_BUGREPORT@])'; \
	  if test "x@HAVE_NOMINATIM_TRUE@" = "x"; then \
	    echo 'm4_define([HAVE_NOMINATIM])'; \
	  fi; \
	} > $(srcdir)/package.m4

.PHONY: check-unit
