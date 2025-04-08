##################################################################################################
##################################################################################################

include $(ROOTDIR)/make.include

TYPE := staticlib
TARGETNAME := http_uploader

INCLUDES += -I $(ROOTDIR)/app/base/qhsm

ifeq ($(ZONED_DATA), yes)
INCLUDES += -I $(ROOTDIR)/app/interface/zoneddata
endif

CCXXFLAGS = -Wall
#CFLAGS =
#CXXFLAGS =
#OFLAGS =
#EXOBJS =
#EXCLUDESRCS =

include $(ROOTDIR)/make.share
