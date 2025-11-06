##################################################################################################
##################################################################################################

include $(ROOTDIR)/make.include

TYPE := bin
TARGETNAME := tbox_app.bin

CCXXFLAGS = -DDEBUG -g

# app module 
OFLAGS = -L $(TARGET_PATH_R) -ltsphu -lassist -lfoton -lgb32960 -lprotocol -lfota -lhttp_uploader -lpoweron_diag -llcctrl -lg6se

ifeq ($(FULLDATA_ACQ), yes)
OFLAGS +=  -lfda
endif

ifeq ($(ZONED_DATA), yes)
OFLAGS +=  -lzoneddata
endif

ifeq ($(DRIVE_BEHAVIOR), yes)
OFLAGS +=  -ldrivebehavior
endif

ifeq ($(CCS), yes)
OFLAGS +=  -lccs
endif

OFLAGS += -lftp -lhttp -lminizip -lzlib -lluajit -lmqtt -lrawcanhttp

ifeq ($(AUTO_REG), yes)
OFLAGS +=  -ludefcfg
endif

# base module
OFLAGS +=  -ltcom -lshell -lscom -lcfg -lgps -lcan -lnm  -lat -lpm -ldev -lupg -lfault -lstatus -ldev_time -lsock -ldsu -luds -luds_client -luds_server -luds_vendor -lJ1939 -lfct -lqhsm -lobs -lmemm
OFLAGS +=  -ldl -lcjson -lpki
# mid module
OFLAGS += -lrds -ldev_rw -lhash -ltimer -llog -ldir -lfile -lshm -lmd5 -lrb -lipc -lmsg -lbase64 -lbcd -luart -lgpio -laudio -li2c -ltz -lpwdg -laes_e -laes -lsha -lnetlink -lsms



# 3rd party module
ifeq ($(PLATFORM), EC20)
OFLAGS += -ldsi_netctrl -ldsutils -lqcmap_client  -lqmi_cci -lqmiservices -lqmi_common_so -lqmi -lql_mgmt_client -lmcm -lql_common_api
OFLAGS += -L $(LIB_PATH_R)  -lql_peripheral -lcurl -lgmssl -lgmcrypto -lioTSecuSrv -lnts_se_sdk -lespi
endif

# OS module
OFLAGS += -lpthread -lrt -lz -ldl -lm

#INCLUDES =
#CCXXFLAGS =
#CFLAGS =
#CXXFLAGS =
#OFLAGS =
#EXOBJS =
#EXCLUDESRCS =


include $(ROOTDIR)/make.share
