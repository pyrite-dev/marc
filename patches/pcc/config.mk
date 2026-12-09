$(OBJPROJ)/config.h: $(TOP)/patches/pcc/config.h
	sed 's/@ARCH@/$(ARCH)/g' $(TOP)/patches/pcc/config.h > $@
