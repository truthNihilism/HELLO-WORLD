cmake_minimum_required(VERSION 2.8)
SET(CMAKE_SYSTEM_NAME Linux)
project(tb_tsp)
######################################################################################################
if("${TARGET}" STREQUAL "AG215S")
  set(TOOLCHAIN_DIR "/opt/AG215X/toolchain/sysroots/x86_64-oesdk-linux/usr/bin/aarch64-oe-linux")
  set(CMAKE_C_COMPILER "${TOOLCHAIN_DIR}/aarch64-oe-linux-gcc")
  set(CMAKE_CXX_COMPILER "${TOOLCHAIN_DIR}/aarch64-oe-linux-g++")
  set(MYSYSROOT "/opt/AG215X/toolchain/sysroots/aarch64-oe-linux")
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_CXX_LINK_FLAGS "${CMAKE_CXX_LINK_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_FIND_ROOT_PATH "${MYSYSROOT}")
  set(COMMONAPI_LINK_DIR "../lib_AG215S")
elseif("${TARGET}" STREQUAL "AG571")
  set(TOOLCHAIN_DIR "/opt/AG55X/ql-ag550qcn-le20-gcc820-v1-toolchain/gcc/usr/bin/arm-oe-linux")
  set(CMAKE_C_COMPILER "${TOOLCHAIN_DIR}/arm-oe-linux-gcc")
  set(CMAKE_CXX_COMPILER "${TOOLCHAIN_DIR}/arm-oe-linux-g++")
  set(MYSYSROOT "/opt/AG571/ql-ol-extsdk-ag571qcnabr03a14m8g_ocpu/ql-sysroots/")
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} --sysroot=${MYSYSROOT} -march=armv7-a -mfpu=neon -mfloat-abi=hard" CACHE INTERNAL "" FORCE)
  set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --sysroot=${MYSYSROOT}  -march=armv7-a -mfpu=neon -mfloat-abi=hard" CACHE INTERNAL "" FORCE)
  set(CMAKE_CXX_LINK_FLAGS "${CMAKE_CXX_LINK_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_FIND_ROOT_PATH "${MYSYSROOT}")
  set(COMMONAPI_LINK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/lib_AG571)
  set(LINKER_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/AG571.ld)
  set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -T ${LINKER_SCRIPT} -Wl,-Map=${TARGET}.map")
 elseif("${TARGET}" STREQUAL "T106")
  set(TOOLCHAIN_DIR "/opt/T106/SDK5.0/sysroots/x86_64/usr/bin/arm-zxic-linux-gnueabi")
  set(CMAKE_C_COMPILER "${TOOLCHAIN_DIR}/arm-zxic-linux-gnueabi-gcc")
  set(CMAKE_CXX_COMPILER "${TOOLCHAIN_DIR}/arm-zxic-linux-gnueabi-g++")
  set(MYSYSROOT "/opt/T106/SDK5.0/sysroots/zx297520v3")
  set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_CXX_LINK_FLAGS "${CMAKE_CXX_LINK_FLAGS} --sysroot=${MYSYSROOT}" CACHE INTERNAL "" FORCE)
  set(CMAKE_FIND_ROOT_PATH "${MYSYSROOT}")
  set(COMMONAPI_LINK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/lib_T106")
  set(LIB_LINK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/mpu/lib")
else()
  set(COMMONAPI_LINK_DIR "../lib")
endif()

if("${PROP_COMPILE_PERSON}" STREQUAL "ENUM_PERSON_ID_NZJ")
  message("debug user:"${PROP_COMPILE_PERSON})
  add_definitions(-DPROP_COMPILE_PERSON=ENUM_PERSON_ID_NZJ)
endif()

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${LIBHEBI_CROSS_GCC_TOOLCHAIN_ARG}")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g -pthread -Wall -std=gnu99 -D_GLIBC_USE_NANOSLEEP -DLINUX -D_FILE_OFFSET_BITS=64")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=gnu99  -ldl")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -funsigned-char -funsigned-bitfields -feliminate-unused-debug-types -fno-tree-fre -fno-tree-pre")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffunction-sections -fdata-sections -fno-jump-tables -fno-strict-aliasing -fno-common")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-duplicate-decl-specifier -Wno-format -Wno-unused-function")
#set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wl,-rpath,/usrdata/current/data/image/ -lcore")

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${LIBHEBI_CROSS_GCC_TOOLCHAIN_ARG}")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread -Wall -std=gnu99 -D_GLIBCXX_USE_NANOSLEEP -DLINUX -D_FILE_OFFSET_BITS=64")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=gnu99 -ldl")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fstack-protector-all")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wstack-protector")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=gnu99 -ldl")
set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE} -s")
set(CMAKE_BUILD_TYPE "RELEASE")
set(CMAKE_SHARED_LIBRARY_LINK_C_FLAGS "")
set(CMAKE_SHARED_LIBRARY_LINK_CXX_FLAGS "")

include_directories(
  gl20
  core
  include
  include/commonapi
  include/curl
  gl20/include
  gl20/ftp
	mpu/include
  mpu/include/openssl
	mpu/app/interface/gb32960
	mpu/app/interface/support
  mpu/app/interface/pki/ioTSecuSrv/include
  mpu/app/interface/foton
	mpu/app/base/shell
	mpu/app/base/tcom
  mpu/app/base/scom
  mpu/app/base/dev
	mpu/mid/dev_rw
)

link_directories(
  ${COMMONAPI_LINK_DIR}
  ${LIB_LINK_DIR}
)

AUX_SOURCE_DIRECTORY(core DIR_SRCS0)
AUX_SOURCE_DIRECTORY(core/memcheck DIR_SRCS19)

if(FALSE)
AUX_SOURCE_DIRECTORY(gl20 DIR_SRCS1)
AUX_SOURCE_DIRECTORY(gl20/active DIR_SRCS2)
AUX_SOURCE_DIRECTORY(gl20/carlock DIR_SRCS3)
AUX_SOURCE_DIRECTORY(gl20/extened_data DIR_SRCS4)
AUX_SOURCE_DIRECTORY(gl20/mqtt DIR_SRCS5)
AUX_SOURCE_DIRECTORY(gl20/nanopb DIR_SRCS6)
AUX_SOURCE_DIRECTORY(gl20/pki DIR_SRCS7)
AUX_SOURCE_DIRECTORY(gl20/rmtctl DIR_SRCS8)
AUX_SOURCE_DIRECTORY(gl20/rmtdiag_odx DIR_SRCS10)
AUX_SOURCE_DIRECTORY(gl20/icurl DIR_SRCS11)
AUX_SOURCE_DIRECTORY(gl20/minizip DIR_SRCS12)
AUX_SOURCE_DIRECTORY(gl20/zlib DIR_SRCS13)
AUX_SOURCE_DIRECTORY(gl20/ble_key DIR_SRCS14)
AUX_SOURCE_DIRECTORY(gl20/drivebehavior DIR_SRCS15)
AUX_SOURCE_DIRECTORY(gl20/lifetime DIR_SRCS16)
AUX_SOURCE_DIRECTORY(gl20/travel_data DIR_SRCS17)
AUX_SOURCE_DIRECTORY(gl20/idps DIR_SRCS18)
else()
AUX_SOURCE_DIRECTORY(mpu/ DIR_SRCS1)
AUX_SOURCE_DIRECTORY(mpu/app/interface/foton DIR_SRCS2)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_aebs_dwarn.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_bigdata.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_can_sample.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_dm1.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_emergencyunlock.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_extend.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_lockcar.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_queue.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_remotediag.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_signals.c)
#list(REMOVE_ITEM DIR_SRCS2 mpu/app/interface/foton/foton_sms.c)
AUX_SOURCE_DIRECTORY(mpu/app/interface/gb32960 DIR_SRCS3)
AUX_SOURCE_DIRECTORY(mpu/app/interface/support DIR_SRCS4)
AUX_SOURCE_DIRECTORY(mpu/app/base/shell        DIR_SRCS5)
AUX_SOURCE_DIRECTORY(mpu/app/base/tcom         DIR_SRCS6)
AUX_SOURCE_DIRECTORY(mpu/app/base/sock         DIR_SRCS7)
AUX_SOURCE_DIRECTORY(mpu/mid/timer             DIR_SRCS8)
AUX_SOURCE_DIRECTORY(mpu/mid/rds               DIR_SRCS9)
AUX_SOURCE_DIRECTORY(mpu/mid/dev_rw            DIR_SRCS10)
AUX_SOURCE_DIRECTORY(mpu/mid/timer             DIR_SRCS11)
AUX_SOURCE_DIRECTORY(mpu/mid/file              DIR_SRCS12)
AUX_SOURCE_DIRECTORY(mpu/app/interface/pki    DIR_SRCS13)
AUX_SOURCE_DIRECTORY(mpu/app/base/scom         DIR_SRCS14)
endif()

SET(SRC
${DIR_SRCS0}
${DIR_SRCS1}
${DIR_SRCS2}
${DIR_SRCS3}
${DIR_SRCS4}
${DIR_SRCS5}
${DIR_SRCS6}
${DIR_SRCS7}
${DIR_SRCS8}
${DIR_SRCS9}
${DIR_SRCS10}
${DIR_SRCS11}
${DIR_SRCS12}
${DIR_SRCS13}
${DIR_SRCS14}
${DIR_SRCS15}
${DIR_SRCS16}
${DIR_SRCS17}
${DIR_SRCS18}
${DIR_SRCS19}
)

ADD_EXECUTABLE(${PROJECT_NAME}  ${SRC})

target_compile_options(${PROJECT_NAME} PUBLIC
    -DFOTON_L5_MERGE
    -DFOTON_FIRMWARE_INTB
)

#   -DFOTON_AUTO_REG
#   -DFOTON_BIGDATA
#   -DFOTON_AEBS_DWARN
#   -DFOTON_DM1
#   -DFOTON_AUTO_OFF_REMOTELOG
#   -DFOTON_ZONED_DATA
#   -DFOTON_FULLDATA_ACQ
#   -DFOTON_DRIVE_BEHAVIOR
#   -DFOTON_UPG_MCUBTL
#   -DFOTON_CCS

if("${TARGET}" STREQUAL "AG571")
target_link_libraries(${PROJECT_NAME} ql_sdk ql_sdk_cmpt)
target_link_libraries(${PROJECT_NAME} task cancb dbc file dir emmc rtc sock mcu in_nslookup funconfig appmem)
target_link_libraries(${PROJECT_NAME} ftp) 
elseif("${TARGET}" STREQUAL "T106")
target_link_libraries(${PROJECT_NAME} core)
else()
endif()
target_link_libraries(${PROJECT_NAME} CommonAPI)
target_link_libraries(${PROJECT_NAME} inlog inshell)
target_link_libraries(${PROJECT_NAME} crypto ssl curl inst_mqtt resolv)
target_link_libraries(${PROJECT_NAME} ModuleCanTpClientIf)
target_link_libraries(${PROJECT_NAME} ModuleParamerClientIf)
target_link_libraries(${PROJECT_NAME} ModuleModemNetDialClientIf)
target_link_libraries(${PROJECT_NAME} ModuleGNSSClientIf) 
target_link_libraries(${PROJECT_NAME} ModuleUpgradeClientIf)
target_link_libraries(${PROJECT_NAME} ModuleUDSClientClientIf) 
target_link_libraries(${PROJECT_NAME} pkiinterface) 
target_link_libraries(${PROJECT_NAME} ModulePMClientIf) 
target_link_libraries(${PROJECT_NAME} ModuleIDPSServiceIf)

#target_link_libraries(${PROJECT_NAME} gmssl gmcrypto ioTSecuSrv nts_se_sdk espi)
target_link_libraries(${PROJECT_NAME} pthread rt z dl m)

# dump include dirs
# get_property(dirs DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY INCLUDE_DIRECTORIES)
# foreach(dir ${dirs})
#   message(STATUS "dirdir='${dir}'")
# endforeach()
# 
# get_cmake_property(_variableNames VARIABLES)
# list (SORT _variableNames)
# foreach (_variableName ${_variableNames})
#     message(STATUS "${_variableName}=${${_variableName}}")
# endforeach()
