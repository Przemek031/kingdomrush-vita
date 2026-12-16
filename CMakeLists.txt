cmake_minimum_required(VERSION 3.5)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
endif()
project(kingdomrush C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
set(VITA_APP_NAME "Kingdom Rush")
set(VITA_TITLEID  "KRSH00001")
set(VITA_VERSION  "01.10")

set(L ${CMAKE_SOURCE_DIR}/vendor/love/src)
set(VGL ${CMAKE_SOURCE_DIR}/vendor/vitaGL)
file(GLOB_RECURSE LOVE_SRC
  ${L}/common/*.cpp ${L}/common/*.c
  ${L}/modules/*.cpp ${L}/modules/*.c
  ${L}/libraries/*.cpp ${L}/libraries/*.c)
list(APPEND LOVE_SRC ${L}/love.cpp)
list(FILTER LOVE_SRC EXCLUDE REGEX "wsocket\\.c$|/luasocket/libluasocket/(unix|serial)\\.c$|/libraries/(enet|luasocket)/|/android\\.cpp$|/ios\\.mm$|/macosx\\.mm$")

add_executable(${PROJECT_NAME} ${LOVE_SRC} source/vita_sdlgl.c source/vita_main.c source/vita_stubs.c source/vita_alloc.c)
target_include_directories(${PROJECT_NAME} PRIVATE
  ${L} ${L}/modules ${L}/libraries
  ${VGL}/source
  $ENV{VITASDK}/arm-vita-eabi/include/SDL2
  $ENV{VITASDK}/arm-vita-eabi/include/luajit-2.1
  $ENV{VITASDK}/arm-vita-eabi/include/freetype2
  $ENV{VITASDK}/arm-vita-eabi/include/AL)
target_compile_definitions(${PROJECT_NAME} PRIVATE LOVE_ENABLE_LUAJIT=1 LUA_USE_POSIX)
set(FORCE "-include ${CMAKE_SOURCE_DIR}/source/vita_sdlgl.h")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O2 -mfpu=neon -Wno-deprecated-declarations")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -mfpu=neon -std=gnu++11 -fpermissive -Wno-deprecated-declarations ${FORCE}")
target_link_libraries(${PROJECT_NAME}
  SDL2 ${VGL}/libvitaGL.a vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub
  luajit-5.1 openal physfs freetype modplug mpg123 theoradec theora vorbisfile vorbis ogg png z bz2
  pthread m stdc++
  SceKernelDmacMgr_stub SceGxm_stub SceDisplay_stub SceCtrl_stub SceTouch_stub SceAudio_stub SceAudioIn_stub
  SceSysmodule_stub ScePower_stub SceAppUtil_stub SceAppMgr_stub SceCommonDialog_stub SceHid_stub SceMotion_stub
  SceIme_stub SceNet_stub SceNetCtl_stub SceRtc_stub SceIofilemgr_stub SceLibKernel_stub SceKernelThreadMgr_stub)
# Large allocations go to their own memory blocks (source/vita_alloc.c).
set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS
  "-Wl,--wrap=malloc,--wrap=free,--wrap=calloc,--wrap=realloc,--wrap=memalign")
# vitaGL (git submodule) is built with its own Makefile.
# HAVE_GC_ON_FINISH: free texture staging memory on glFinish (needed for level loading).
# HAVE_WRAPPED_ALLOCATORS: vitaGL keeps its GPU buffers in the GPU-mapped heap
# (it calls __real_malloc), since malloc itself is wrapped by source/vita_alloc.c.
add_custom_command(OUTPUT ${VGL}/libvitaGL.a
  COMMAND make -C ${VGL} HAVE_GC_ON_FINISH=1 HAVE_WRAPPED_ALLOCATORS=1
  COMMENT "Building vitaGL")
add_custom_target(vitagl DEPENDS ${VGL}/libvitaGL.a)
add_dependencies(${PROJECT_NAME} vitagl)

vita_create_self(eboot.bin ${PROJECT_NAME} UNSAFE)
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} eboot.bin VERSION ${VITA_VERSION} NAME ${VITA_APP_NAME}
  FILE extras/livearea/icon0.png sce_sys/icon0.png
  FILE extras/livearea/bg.png sce_sys/livearea/contents/bg.png
  FILE extras/livearea/startup.png sce_sys/livearea/contents/startup.png
  FILE extras/livearea/template.xml sce_sys/livearea/contents/template.xml
  FILE overlay/features.lua overlay/features.lua
  FILE overlay/jni_android.lua overlay/jni_android.lua
  FILE overlay/jni_android.lua overlay/all-phone/jni_android.lua
  FILE overlay/_assets/all-phone/shaders/p_bands.c overlay/_assets/all-phone/shaders/p_bands.c
  FILE overlay/_assets/all-phone/shaders/p_edge_blur.c overlay/_assets/all-phone/shaders/p_edge_blur.c
  FILE overlay/_assets/all-phone/shaders/p_glow.c overlay/_assets/all-phone/shaders/p_glow.c
  FILE overlay/_assets/all-phone/shaders/p_outline.c overlay/_assets/all-phone/shaders/p_outline.c
  FILE nodata/conf.lua nodata/conf.lua
  FILE nodata/main.lua nodata/main.lua)
