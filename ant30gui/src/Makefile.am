## Process this file with automake to produce Makefile.in

INCLUDES = \
	-DPACKAGE_PREFIX=\""$(prefix)"\" \
	-DPACKAGE_DATA_DIR=\""$(datadir)"\" \
	-DPACKAGE_LOCALE_DIR=\""$(prefix)/$(DATADIRNAME)/locale"\" \
	@PACKAGE_CFLAGS@ -I$(LIBTKB_DIR)/src

bin_PROGRAMS = tkb32clgui ant30ctl
dist_bin_SCRIPTS = ant30-observe.sh ant30-status.sh
ant30ctl_SOURCES = ant30ctl.cpp import/tkb32clFunc.cpp import/tkb32clPort.cpp import/errno.cpp
ant30ctl_LDADD = $(GUI_LIBTKB) -lpthread

tkb32clgui_SOURCES = \
	main.c \
	support.c support.h \
	interface.c interface.h \
	callbacks.c callbacks.h \
	callbacksSub.c callbacksSub.h \
	import/tkb32clFunc.cpp import/tkb32clFunc.h \
	import/tkb32clPort.cpp import/tkb32clPort.h \
	import/errno.cpp import/errno.h

tkb32clgui_LDADD = @PACKAGE_LIBS@ $(INTLLIBS) $(GUI_LIBTKB)
#tkb32clgui_LDADD = @PACKAGE_LIBS@ $(INTLLIBS) -L/usr/local/FFC/lib -lssl2 -lstd6b ../../libtkb/export/libtkb_ffc.a

# Keep the GUI library separate from the antenna control build.
LIBTKB_DIR = $(abspath $(srcdir)/../../package/libtkb)
GUI_LIBTKB = .libtkb/libtkb.a
LIBTKB_SOURCES = $(wildcard $(LIBTKB_DIR)/src/*/*.cpp $(LIBTKB_DIR)/src/*/*.h $(LIBTKB_DIR)/src/*.h)
TCS_BIN_DIR = $(abspath $(top_srcdir)/../tcs01/bin)

all-local: $(bin_PROGRAMS) $(addprefix $(srcdir)/,$(dist_bin_SCRIPTS))
	mkdir -p "$(TCS_BIN_DIR)"
	$(INSTALL_PROGRAM) -C $(bin_PROGRAMS) "$(TCS_BIN_DIR)"
	$(INSTALL_SCRIPT) -C $(addprefix $(srcdir)/,$(dist_bin_SCRIPTS)) "$(TCS_BIN_DIR)"

$(GUI_LIBTKB): $(LIBTKB_DIR)/Makefile $(LIBTKB_SOURCES) Makefile
	mkdir -p $(@D)
	$(MAKE) -B -C $(@D) -f "$(LIBTKB_DIR)/Makefile" \
		SRCDIR="$(LIBTKB_DIR)/src" LIBDIR=. CCP="$(CXX)" \
		CFLAGS="$(CXXFLAGS)" CPPFLAGS="$(CPPFLAGS)" native

clean-local:
	rm -rf .libtkb
