# Build UltraVNC Server for 64-bit Windows with mingw-w64 GCC.
#
# macOS (cross-compile):
#   brew install mingw-w64 cmake nasm
#   make -j
#
# Windows, MSYS2 UCRT64 shell:
#   pacman -S make git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-nasm
#   make -j
#
# Third-party libraries are downloaded and built as static libraries under
# $(BUILD)/deps-* on the first run. Results in $(BUILD), with the third-party
# and GCC runtimes linked in: winvnc.exe, setpasswd.exe, setcad.exe
#
# Windows only: `make installer` builds the Raden setup with Inno Setup into
# installer/setupfile, signed with C:\signtool\signtool.cmd (`make installer SIGNTOOL=`
# for an unsigned one).

HOST    ?= x86_64-w64-mingw32
BUILD   ?= build/mingw64
DL      ?= build/dl

# MSYS2 installs the native toolchain without the target prefix.
CROSS   ?= $(if $(shell command -v $(HOST)-windres),$(HOST)-)
CC      := $(CROSS)gcc
CXX     := $(CROSS)g++
WINDRES := $(CROSS)windres

ifdef MSYSTEM
CMAKE_GEN := MSYS Makefiles
native     = $(shell cygpath -m $(1))
else
CMAKE_GEN := Unix Makefiles
native     = $(1)
endif
SHA256SUM := $(if $(shell command -v sha256sum),sha256sum,shasum -a 256)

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

CMAKE_COMMON := \
	-DCMAKE_SYSTEM_NAME=Windows \
	-DCMAKE_SYSTEM_PROCESSOR=AMD64 \
	-DCMAKE_C_COMPILER=$(CC) \
	-DCMAKE_CXX_COMPILER=$(CXX) \
	-DCMAKE_RC_COMPILER=$(WINDRES) \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_INSTALL_LIBDIR=lib \
	-DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
	-DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
	-DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
	-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
	-DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
	-DBUILD_SHARED_LIBS=OFF \
	-DBUILD_TESTING=OFF

ZSTD_OPTS    := -DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_SHARED=OFF -DZSTD_BUILD_STATIC=ON \
                -DZSTD_BUILD_TESTS=OFF -DZSTD_MULTITHREAD_SUPPORT=OFF
JPEG_OPTS    := -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=OFF -DWITH_TOOLS=OFF \
                -DWITH_TESTS=OFF -DCMAKE_ASM_NASM_COMPILER=nasm
XZ_OPTS      := -DXZ_NLS=OFF -DXZ_DOC=OFF -DXZ_TOOL_XZ=OFF -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF \
                -DXZ_TOOL_LZMAINFO=OFF -DXZ_TOOL_SCRIPTS=OFF -DXZ_TOOL_SYMLINKS=OFF -DXZ_TOOL_SYMLINKS_LZMA=OFF
SODIUM_OPTS  := --host=$(HOST) --disable-shared --enable-static --disable-dependency-tracking
MINIZIP_OPTS := -DMZ_COMPAT=OFF -DMZ_FETCH_LIBS=OFF -DMZ_ZLIB=ON -DMZ_BZIP2=OFF -DMZ_LZMA=OFF \
                -DMZ_ZSTD=OFF -DMZ_OPENSSL=OFF -DMZ_LIBBSD=OFF -DMZ_ICONV=OFF

# The libraries go to a directory named after everything that affects them, so
# changing a version, an option or the compiler builds a fresh set.
DEPS_CONFIG := $(ZLIB_SHA) $(ZSTD_SHA) $(JPEG_SHA) $(XZ_SHA) $(SODIUM_SHA) $(MINIZIP_SHA) \
               $(CMAKE_COMMON) $(ZSTD_OPTS) $(JPEG_OPTS) $(XZ_OPTS) $(SODIUM_OPTS) $(MINIZIP_OPTS) \
               $(shell $(CC) -dumpfullversion 2>/dev/null)
DEPS_ID := $(shell printf '%s' '$(DEPS_CONFIG)' | $(SHA256SUM) | cut -c1-12)
DEPS    := $(abspath $(BUILD)/deps-$(DEPS_ID))
NDEPS   := $(call native,$(DEPS))
DEPSRC  := $(BUILD)/deps-src
STAMP   := $(DEPS)/.stamp

CMAKE_CROSS := $(CMAKE_COMMON) \
	-DCMAKE_INSTALL_PREFIX=$(NDEPS) \
	-DCMAKE_PREFIX_PATH=$(NDEPS) \
	-DCMAKE_FIND_ROOT_PATH=$(NDEPS)

# $(call fetch,name,url,sha256) -> unpacked source in $(DEPSRC)/name
define fetch
	@mkdir -p $(DL) $(DEPSRC)
	@test -f $(DL)/$(notdir $(2)) || curl -fL -o $(DL)/$(notdir $(2)).part $(2)
	@test ! -f $(DL)/$(notdir $(2)).part || mv $(DL)/$(notdir $(2)).part $(DL)/$(notdir $(2))
	@echo "$(3)  $(DL)/$(notdir $(2))" | $(SHA256SUM) -c -
	rm -rf $(DEPSRC)/$(1) && mkdir -p $(DEPSRC)/$(1)
	tar -xzf $(DL)/$(notdir $(2)) -C $(DEPSRC)/$(1) --strip-components=1
endef

# $(call cmake_dep,name,source subdir,options)
define cmake_dep
	cmake -S $(DEPSRC)/$(1)/$(2) -B $(DEPSRC)/$(1)/_build -G "$(CMAKE_GEN)" $(CMAKE_CROSS) $(3)
	cmake --build $(DEPSRC)/$(1)/_build -j
	cmake --install $(DEPSRC)/$(1)/_build
endef

$(DEPS)/lib/libz.a:
	$(call fetch,zlib,$(ZLIB_URL),$(ZLIB_SHA))
	$(MAKE) -C $(DEPSRC)/zlib -f win32/Makefile.gcc PREFIX=$(CROSS) libz.a
	mkdir -p $(DEPS)/include $(DEPS)/lib
	cp $(DEPSRC)/zlib/zlib.h $(DEPSRC)/zlib/zconf.h $(DEPS)/include/
	cp $(DEPSRC)/zlib/libz.a $(DEPS)/lib/

$(DEPS)/lib/libzstd.a:
	$(call fetch,zstd,$(ZSTD_URL),$(ZSTD_SHA))
	$(call cmake_dep,zstd,build/cmake,$(ZSTD_OPTS))

$(DEPS)/lib/libjpeg.a:
	$(call fetch,jpeg,$(JPEG_URL),$(JPEG_SHA))
	$(call cmake_dep,jpeg,,$(JPEG_OPTS))

$(DEPS)/lib/liblzma.a:
	$(call fetch,xz,$(XZ_URL),$(XZ_SHA))
	$(call cmake_dep,xz,,$(XZ_OPTS))

$(DEPS)/lib/libsodium.a:
	$(call fetch,sodium,$(SODIUM_URL),$(SODIUM_SHA))
	cd $(DEPSRC)/sodium && ./configure --prefix=$(DEPS) $(SODIUM_OPTS)
	$(MAKE) -C $(DEPSRC)/sodium install

$(DEPS)/lib/libminizip-ng.a: $(DEPS)/lib/libz.a
	$(call fetch,minizip,$(MINIZIP_URL),$(MINIZIP_SHA))
	$(call cmake_dep,minizip,,$(MINIZIP_OPTS) -DZLIB_ROOT=$(NDEPS))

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
	$(addprefix winvnc/winvnc/, \
		cadthread.cpp CpuUsage.cpp credentials.cpp \
		DlgChangePassword.cpp Dtwinver.cpp DxgiSource.cpp GdiSource.cpp getinfo.cpp \
		HelperFunctions.cpp HideDesktop.cpp LayeredWindows.cpp \
		MouseSimulator.cpp PropertiesDialog.cpp rfbRegion_win32.cpp \
		rfbRegion_X11.cxx rfbUpdateTracker.cpp RulesListView.cpp \
		SchannelTLS.cpp ScSelect.cpp SettingsManager.cpp \
		stdhdrs.cpp TextChat.cpp translate.cpp UdpEchoServer.cpp \
		UltraVNCService.cpp uvncUiAccess.cpp vncabout.cpp \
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
obj          = $(patsubst %,$(OBJDIR)/%.o,$(1))
SERVER_OBJ  := $(call obj,$(SERVER_SRC))
BUILDTIME_O := $(OBJDIR)/winvnc/winvnc/buildtime.cpp.o
RES_O       := $(OBJDIR)/winvnc/winvnc/winvnc.rc.o

SETPASSWD_OBJ := $(call obj,$(addprefix setpasswd/setpasswd/,inifile.cpp setpasswd.cpp stdafx.cpp setpasswd.rc))
SETCAD_OBJ    := $(call obj,$(addprefix setcad/setcad/,setcad.cpp stdafx.cpp setcad.rc))
CLIPBOARD_TEST_O := $(call obj,tests/clipboard.cpp)
ALL_OBJ       := $(SERVER_OBJ) $(BUILDTIME_O) $(SETPASSWD_OBJ) $(SETCAD_OBJ) $(CLIPBOARD_TEST_O)

DEFINES  := -DNDEBUG -D__WIN32__ -DWIN32 -D_WINDOWS -DXMD_H -D_WINSTATIC \
            -D_X64 -D_XZ -D_RDPMODE -D_VCPKG -DLZMA_API_STATIC -DSODIUM_STATIC
INCLUDES := -I. -Iwinvnc -Iomnithread -I$(NDEPS)/include
WARN     := -w
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
ALL_CFLAGS    = $(CFLAGS) $(WARN) $(DEFINES) $(INCLUDES) -MMD -MP
ALL_CXXFLAGS  = $(CXXFLAGS) -std=gnu++17 -fpermissive $(WARN) $(DEFINES) $(INCLUDES) -MMD -MP

LDFLAGS ?= -s
SYSLIBS := -lws2_32 -lwinmm -lversion -lwtsapi32 -luserenv -ld3d11 -ldxgi -lbcrypt \
           -lncrypt -lcrypt32 -lsecur32 -lcomctl32 -lcomdlg32 -ldwmapi -limm32 \
           -liphlpapi -lshlwapi -lnetapi32 -lole32 -loleaut32 -luuid -lgdi32 \
           -luser32 -ladvapi32 -lshell32

BINARIES := $(addprefix $(BUILD)/,winvnc.exe setpasswd.exe setcad.exe)

.PHONY: all server deps installer test clipboard-test clean distclean FORCE
.DELETE_ON_ERROR:
.DEFAULT_GOAL := all

all: $(BINARIES)
server: $(BUILD)/winvnc.exe

$(BUILD)/winvnc.exe: $(SERVER_OBJ) $(BUILDTIME_O) $(RES_O)
	$(CXX) -mwindows -static -o $@ $^ $(LDFLAGS) -L$(NDEPS)/lib $(addprefix -l,$(DEP_LIBS)) $(SYSLIBS)

$(SETPASSWD_OBJ): DEFINES := -DNDEBUG -DWIN32 -D_CONSOLE
$(BUILD)/setpasswd.exe: $(SETPASSWD_OBJ)
	$(CXX) -static -o $@ $^ $(LDFLAGS) -lbcrypt -lshell32 -ladvapi32

$(SETCAD_OBJ): DEFINES := -DNDEBUG -DWIN32 -D_CONSOLE -DUNICODE -D_UNICODE
$(BUILD)/setcad.exe: $(SETCAD_OBJ)
	$(CXX) -municode -static -o $@ $^ $(LDFLAGS) -ladvapi32

$(OBJDIR)/%.c.o: %.c $(STAMP)
	@mkdir -p $(dir $@)
	$(CC) $(ALL_CFLAGS) -c $< -o $@

$(OBJDIR)/%.cpp.o: %.cpp $(STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

$(OBJDIR)/%.cxx.o: %.cxx $(STAMP)
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

# Rebuilt on every link so the About box shows the build time.
$(BUILDTIME_O): winvnc/winvnc/buildtime.cpp FORCE
	@mkdir -p $(dir $@)
	$(CXX) $(ALL_CXXFLAGS) -c $< -o $@

NOVNC := 3rdparty/noVNC/core/base64.js

$(NOVNC):
	git submodule update --init 3rdparty/noVNC

$(RES_O): | $(NOVNC)

# windres resolves paths in a .rc file against the current directory.
$(OBJDIR)/%.rc.o: %.rc
	@mkdir -p $(dir $@)
	cd $(dir $<) && $(WINDRES) -DNDEBUG -D_X64 -O coff $(notdir $<) -o $(abspath $@)

# Host-compiled tests of the platform-independent capture code.
HOSTCXX ?= c++
test: $(BUILD)/host/capture_geometry_test
	$<

$(BUILD)/host/capture_geometry_test: tests/capture_geometry_test.cpp winvnc/winvnc/CaptureGeometry.h
	@mkdir -p $(dir $@)
	$(HOSTCXX) -std=c++17 -Wall -Wextra -O2 -Iwinvnc/winvnc -o $@ $<

clipboard-test: tests/clipboard.exe

tests/clipboard.exe: $(CLIPBOARD_TEST_O) $(call obj,common/Clipboard.cpp rdr/ZlibInStream.cxx rdr/ZlibOutStream.cxx)
	$(CXX) -static -o $@ $^ $(LDFLAGS) -L$(NDEPS)/lib -lz -luser32

ISCC     ?= $(or $(shell command -v iscc),/c/Program Files (x86)/Inno Setup 6/ISCC.exe)
SIGNTOOL ?= C:\signtool\signtool.cmd

# MSYS2 would rewrite the /D and /S switches as paths.
installer: $(BINARIES)
	MSYS2_ARG_CONV_EXCL='*' "$(ISCC)" /DBinDir=$(call native,$(abspath $(BUILD))) \
		$(if $(SIGNTOOL),/DSign '/Ssigntool=$(SIGNTOOL) $$f') installer/UltraVNC_raden_x64.iss

clean:
	rm -rf $(OBJDIR) $(BINARIES) tests/clipboard.exe

distclean:
	rm -rf $(BUILD) $(DL)
	rm -f tests/clipboard.exe

-include $(ALL_OBJ:.o=.d)
