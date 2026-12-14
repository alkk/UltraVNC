# Cross-compile UltraVNC Server (winvnc.exe) for 64-bit Windows with mingw-w64.
#
#   brew install mingw-w64 cmake nasm
#   make -j
#
# Third-party libraries are downloaded and built as static libraries under
# $(BUILD)/deps on the first run. The result is a single static executable:
# $(BUILD)/winvnc.exe

HOST    ?= x86_64-w64-mingw32
BUILD   ?= build/mingw64
DL      ?= build/dl

CC      := $(HOST)-gcc
CXX     := $(HOST)-g++
WINDRES := $(HOST)-windres
AR      := $(HOST)-ar

DEPS    := $(abspath $(BUILD)/deps)
DEPSRC  := $(BUILD)/deps-src
STAMP   := $(DEPS)/.stamp

ZLIB_VER      := 1.3.1
ZLIB_SHA      := 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
ZLIB_URL      := https://github.com/madler/zlib/releases/download/v$(ZLIB_VER)/zlib-$(ZLIB_VER).tar.gz
ZSTD_VER      := 1.5.7
ZSTD_SHA      := eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3
ZSTD_URL      := https://github.com/facebook/zstd/releases/download/v$(ZSTD_VER)/zstd-$(ZSTD_VER).tar.gz
JPEG_VER      := 3.1.2
JPEG_SHA      := 8f0012234b464ce50890c490f18194f913a7b1f4e6a03d6644179fa0f867d0cf
JPEG_URL      := https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/$(JPEG_VER)/libjpeg-turbo-$(JPEG_VER).tar.gz
XZ_VER        := 5.8.1
XZ_SHA        := 507825b599356c10dca1cd720c9d0d0c9d5400b9de300af00e4d1ea150795543
XZ_URL        := https://github.com/tukaani-project/xz/releases/download/v$(XZ_VER)/xz-$(XZ_VER).tar.gz
SODIUM_VER    := 1.0.20
SODIUM_SHA    := ebb65ef6ca439333c2bb41a0c1990587288da07f6c7fd07cb3a18cc18d30ce19
SODIUM_URL    := https://github.com/jedisct1/libsodium/releases/download/$(SODIUM_VER)-RELEASE/libsodium-$(SODIUM_VER).tar.gz
MINIZIP_VER   := 4.0.10
MINIZIP_SHA   := c362e35ee973fa7be58cc5e38a4a6c23cc8f7e652555daf4f115a9eb2d3a6be7
MINIZIP_URL   := https://github.com/zlib-ng/minizip-ng/archive/refs/tags/$(MINIZIP_VER).tar.gz

CMAKE_CROSS := \
	-DCMAKE_SYSTEM_NAME=Windows \
	-DCMAKE_SYSTEM_PROCESSOR=AMD64 \
	-DCMAKE_C_COMPILER=$(CC) \
	-DCMAKE_CXX_COMPILER=$(CXX) \
	-DCMAKE_RC_COMPILER=$(WINDRES) \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_INSTALL_PREFIX=$(DEPS) \
	-DCMAKE_INSTALL_LIBDIR=lib \
	-DCMAKE_PREFIX_PATH=$(DEPS) \
	-DCMAKE_FIND_ROOT_PATH=$(DEPS) \
	-DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
	-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
	-DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
	-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
	-DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
	-DBUILD_SHARED_LIBS=OFF \
	-DBUILD_TESTING=OFF

# $(call fetch,name,url,sha256) -> unpacked source in $(DEPSRC)/name
define fetch
	@mkdir -p $(DL) $(DEPSRC)
	@test -f $(DL)/$(notdir $(2)) || curl -fL -o $(DL)/$(notdir $(2)).part $(2)
	@test ! -f $(DL)/$(notdir $(2)).part || mv $(DL)/$(notdir $(2)).part $(DL)/$(notdir $(2))
	@echo "$(3)  $(DL)/$(notdir $(2))" | shasum -a 256 -c -
	rm -rf $(DEPSRC)/$(1) && mkdir -p $(DEPSRC)/$(1)
	tar -xzf $(DL)/$(notdir $(2)) -C $(DEPSRC)/$(1) --strip-components=1
endef

# $(call cmake_dep,name,source subdir,options)
define cmake_dep
	cmake -S $(DEPSRC)/$(1)/$(2) -B $(DEPSRC)/$(1)/_build -G "Unix Makefiles" $(CMAKE_CROSS) $(3)
	cmake --build $(DEPSRC)/$(1)/_build -j
	cmake --install $(DEPSRC)/$(1)/_build
endef

$(DEPS)/lib/libz.a:
	$(call fetch,zlib,$(ZLIB_URL),$(ZLIB_SHA))
	$(MAKE) -C $(DEPSRC)/zlib -f win32/Makefile.gcc PREFIX=$(HOST)- libz.a
	mkdir -p $(DEPS)/include $(DEPS)/lib
	cp $(DEPSRC)/zlib/zlib.h $(DEPSRC)/zlib/zconf.h $(DEPS)/include/
	cp $(DEPSRC)/zlib/libz.a $(DEPS)/lib/

$(DEPS)/lib/libzstd.a:
	$(call fetch,zstd,$(ZSTD_URL),$(ZSTD_SHA))
	$(call cmake_dep,zstd,build/cmake,-DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_SHARED=OFF -DZSTD_BUILD_STATIC=ON -DZSTD_BUILD_TESTS=OFF -DZSTD_MULTITHREAD_SUPPORT=OFF)

$(DEPS)/lib/libjpeg.a:
	$(call fetch,jpeg,$(JPEG_URL),$(JPEG_SHA))
	$(call cmake_dep,jpeg,,-DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=OFF -DWITH_TOOLS=OFF -DWITH_TESTS=OFF -DCMAKE_ASM_NASM_COMPILER=nasm)

$(DEPS)/lib/liblzma.a:
	$(call fetch,xz,$(XZ_URL),$(XZ_SHA))
	$(call cmake_dep,xz,,-DXZ_NLS=OFF -DXZ_DOC=OFF -DXZ_TOOL_XZ=OFF -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF -DXZ_TOOL_LZMAINFO=OFF -DXZ_TOOL_SCRIPTS=OFF -DXZ_TOOL_SYMLINKS=OFF -DXZ_TOOL_SYMLINKS_LZMA=OFF)

$(DEPS)/lib/libsodium.a:
	$(call fetch,sodium,$(SODIUM_URL),$(SODIUM_SHA))
	cd $(DEPSRC)/sodium && ./configure --host=$(HOST) --prefix=$(DEPS) --disable-shared --enable-static --disable-dependency-tracking
	$(MAKE) -C $(DEPSRC)/sodium install

$(DEPS)/lib/libminizip-ng.a: $(DEPS)/lib/libz.a
	$(call fetch,minizip,$(MINIZIP_URL),$(MINIZIP_SHA))
	$(call cmake_dep,minizip,,-DMZ_COMPAT=OFF -DMZ_FETCH_LIBS=OFF -DMZ_ZLIB=ON -DMZ_BZIP2=OFF -DMZ_LZMA=OFF -DMZ_ZSTD=OFF -DMZ_OPENSSL=OFF -DMZ_LIBBSD=OFF -DMZ_ICONV=OFF -DZLIB_ROOT=$(DEPS))

DEP_LIBS := minizip-ng jpeg zstd lzma sodium z

$(STAMP): $(foreach l,$(DEP_LIBS),$(DEPS)/lib/lib$(l).a)
	touch $@

deps: $(STAMP)


SERVER_SRC := \
	DSMPlugin/DSMPlugin.cpp \
	common/Clipboard.cpp \
	common/d3des.c \
	common/Hyperlinks.cpp \
	common/inifile.cpp \
	common/UltraVncZ.cpp \
	common/win32_helpers.cpp \
	common/ZipUnzip/MiniZipNG.cpp \
	lzo/minilzo.c \
	rfb/dh.cpp \
	omnithread/nt.cpp \
	$(addprefix rdr/, \
		FdInStream.cxx FdOutStream.cxx InStream.cxx NullOutStream.cxx \
		xzInStream.cxx xzOutStream.cxx ZlibInStream.cxx ZlibOutStream.cxx \
		ZstdInStream.cxx ZstdOutStream.cxx) \
	winvnc/loadmemory/loadDllFromMemory.cpp \
	winvnc/loadmemory/MemoryModule.c \
	$(addprefix winvnc/winvnc/, \
		benchmark.cpp cadthread.cpp CpuUsage.cpp credentials.cpp \
		DeskdupEngine.cpp DlgChangePassword.cpp Dtwinver.cpp getinfo.cpp \
		HelperFunctions.cpp HideDesktop.cpp IPC.cpp LayeredWindows.cpp \
		MouseSimulator.cpp PropertiesDialog.cpp rfbRegion_win32.cpp \
		rfbRegion_X11.cxx rfbUpdateTracker.cpp RulesListView.cpp \
		SchannelTLS.cpp ScreenCapture.cpp ScSelect.cpp SettingsManager.cpp \
		stdhdrs.cpp TextChat.cpp translate.cpp UdpEchoServer.cpp \
		UltraVNCService.cpp uvncUiAccess.cpp videodriver.cpp \
		videodrivercheck.cpp VirtualDisplay.cpp vistahook.cpp vncabout.cpp \
		vncacceptdialog.cpp vncauth.c vncbuffer.cpp vncclient.cpp \
		vncconndialog.cpp vncdesktop.cpp vncdesktopsink.cpp vncDesktopSW.cpp \
		vncdesktopthread.cpp vncencodecorre.cpp vncencodehext.cpp \
		vncencoder.cpp vncencoderCursor.cpp vncencoderre.cpp \
		vncEncodeTight.cpp vncEncodeUltra.cpp vncEncodeUltra2.cpp \
		vncEncodeXZ.cpp vncEncodeZlib.cpp vncEncodeZlibHex.cpp \
		vncencodezrle.cpp vnchttpconnect.cpp vncinsthandler.cpp vnckeymap.cpp \
		vncListDlg.cpp vnclog.cpp vncmenu.cpp vncMultiMonitor.cpp vncntlm.cpp \
		vncOSVersion.cpp vncserver.cpp vncsetauth.cpp vncsockconnect.cpp \
		vnctimedmsgbox.cpp vsocket.cpp winvnc.cpp)

OBJDIR      := $(BUILD)/obj
SERVER_OBJ  := $(patsubst %,$(OBJDIR)/%.o,$(SERVER_SRC))
BUILDTIME_O := $(OBJDIR)/winvnc/winvnc/buildtime.cpp.o
RES_O       := $(OBJDIR)/winvnc/winvnc/winvnc.rc.o

DEFINES  := -DNDEBUG -D__x86__ -D__WIN32__ -DWIN32 -D_WINDOWS -DXMD_H -D_WINSTATIC \
            -D_X64 -D_XZ -D_RDPMODE -D_VCPKG -DLZMA_API_STATIC -DSODIUM_STATIC
INCLUDES := -I. -Iwinvnc -Iomnithread -I$(DEPS)/include
WARN     := -w
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
ALL_CFLAGS   := $(CFLAGS) $(WARN) $(DEFINES) $(INCLUDES) -MMD -MP
ALL_CXXFLAGS := $(CXXFLAGS) -std=gnu++17 -fpermissive $(WARN) $(DEFINES) $(INCLUDES) -MMD -MP

LDFLAGS ?= -s
SYSLIBS := -lws2_32 -lwinmm -lversion -lwtsapi32 -luserenv -ld3d11 -ldxgi -lbcrypt \
           -lncrypt -lcrypt32 -lsecur32 -lcomctl32 -lcomdlg32 -ldwmapi -limm32 \
           -liphlpapi -lshlwapi -lnetapi32 -lole32 -loleaut32 -luuid -lgdi32 \
           -luser32 -ladvapi32 -lshell32

.PHONY: all server deps clean distclean FORCE
.DEFAULT_GOAL := server

all server: $(BUILD)/winvnc.exe

$(BUILD)/winvnc.exe: $(SERVER_OBJ) $(BUILDTIME_O) $(RES_O)
	$(CXX) -mwindows -static -o $@ $^ $(LDFLAGS) -L$(DEPS)/lib $(addprefix -l,$(DEP_LIBS)) $(SYSLIBS)

$(OBJDIR)/%.c.o: %.c | $(STAMP)
	@mkdir -p $(dir $@)
	$(CC) $(ALL_CFLAGS) -c $< -o $@

$(OBJDIR)/%.cpp.o: %.cpp | $(STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

$(OBJDIR)/%.cxx.o: %.cxx | $(STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

# Rebuilt on every link so the About box shows the build time.
$(BUILDTIME_O): winvnc/winvnc/buildtime.cpp FORCE
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

NOVNC := 3rdparty/noVNC/core/base64.js

$(NOVNC):
	git submodule update --init 3rdparty/noVNC

$(RES_O): winvnc/winvnc/winvnc.rc | $(NOVNC)
	@mkdir -p $(dir $@)
	cd $(dir $<) && $(WINDRES) -DNDEBUG -D_X64 -O coff $(notdir $<) -o $(abspath $@)

clean:
	rm -rf $(OBJDIR) $(BUILD)/winvnc.exe

distclean:
	rm -rf $(BUILD) $(DL)

-include $(SERVER_OBJ:.o=.d)
