PKG_OBJDIR = $(OBJ)/usr.sbin/pkg_install
PKG_LIBDIR = $(PKG_OBJDIR)/lib
PKGLIB = $(PKG_OBJDIR)/libinstall.a

PKG_DISTLIB_SRCS = \
	external/pkg_install/dist/lib/automatic.c \
	external/pkg_install/dist/lib/conflicts.c \
	external/pkg_install/dist/lib/dewey.c \
	external/pkg_install/dist/lib/fexec.c \
	external/pkg_install/dist/lib/file.c \
	external/pkg_install/dist/lib/global.c \
	external/pkg_install/dist/lib/iterate.c \
	external/pkg_install/dist/lib/license.c \
	external/pkg_install/dist/lib/lpkg.c \
	external/pkg_install/dist/lib/opattern.c \
	external/pkg_install/dist/lib/parse-config.c \
	external/pkg_install/dist/lib/pkgdb.c \
	external/pkg_install/dist/lib/pkg_io.c \
	external/pkg_install/dist/lib/plist.c \
	external/pkg_install/dist/lib/remove.c \
	external/pkg_install/dist/lib/str.c \
	external/pkg_install/dist/lib/version.c \
	external/pkg_install/dist/lib/var.c \
	external/pkg_install/dist/lib/vulnerabilities-file.c \
	external/pkg_install/dist/lib/xwrapper.c

PKG_COMPAT_SRCS = \
	external/pkg_install/compat/compat.c \
	external/pkg_install/compat/db.c \
	external/pkg_install/compat/fetch.c \
	external/pkg_install/compat/fnmatch.c \
	external/pkg_install/compat/hashhl.c \
	external/pkg_install/compat/md5.c \
	external/pkg_install/compat/sha1.c \
	external/pkg_install/compat/sha2.c \
	external/pkg_install/compat/signature_stub.c

PKG_LIB_OBJS = $(foreach s,$(PKG_DISTLIB_SRCS) $(PKG_COMPAT_SRCS),$(PKG_LIBDIR)/$(basename $(notdir $(s))).o)

$(PKG_LIBDIR)/%.o: $(TOP)/external/pkg_install/dist/lib/%.c
	@mkdir -p $(PKG_LIBDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(PKG_LIBDIR)/%.o: $(TOP)/external/pkg_install/compat/%.c
	@mkdir -p $(PKG_LIBDIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(PKGLIB): $(PKG_LIB_OBJS)
	rm -f $@
	$(AR) $(ARFLAGS) $@ $(PKG_LIB_OBJS)

ifeq ($(SHARED),1)
PKG_LIBS = $(ROOT)/lib/libarchive.so $(ROOT)/lib/libz.so
else
PKG_LIBS = $(ROOT)/lib/libarchive.a $(ROOT)/lib/libz.a
endif
LIBS += $(PKGLIB) $(PKG_LIBS)

$(ROOT)/usr/sbin/$(PKG_PROG): $(PKGLIB) $(PKG_LIBS)

.PHONY: clean-pkg-install-lib
clean-pkg-install-lib:
	rm -f $(PKGLIB) $(PKG_LIB_OBJS)

clean: clean-pkg-install-lib
