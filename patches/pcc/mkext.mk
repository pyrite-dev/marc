$(OBJPROJ)/external.h $(OBJPROJ)/external.c: $(TOP)/external/pcc/mip/mkext.c $(TOP)/external/pcc/mip/common.c $(TOP)/external/pcc/arch/$(ARCH)/table.c
	gcc $(CPPFLAGS) -DMKEXT -o $(OBJPROJ)/mkext $(TOP)/external/pcc/mip/mkext.c $(TOP)/external/pcc/mip/common.c $(TOP)/external/pcc/arch/$(ARCH)/table.c
	cd $(OBJPROJ) && ./mkext
