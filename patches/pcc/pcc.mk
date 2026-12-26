PCC_HOST_CPPFLAGS = -I$(OBJPROJ) -I$(TOP)/patches/pcc -I$(TOP)/external/pcc/common -I$(TOP)/external/pcc/mip -I$(TOP)/external/pcc/arch/$(ARCH) -Dmach_$(ARCH) -Dos_marc -DARCH='"$(ARCH)"' -DGCC_COMPAT
CPPFLAGS += $(PCC_HOST_CPPFLAGS)
PREREQS += $(OBJPROJ)/config.h
