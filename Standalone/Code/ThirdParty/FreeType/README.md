FreeType 2.13.3
=========================
Compiled with VS 2022 17.11.0 (toolset v143)

Configuration: Release

macOS (mac/arm64/libfreetype.a)
-------------------------------
Static library built from the official freetype-2.13.3.tar.xz
(SHA-256 0550350666d427c74daeb85d5ac7bb353acba5f76956395995311a9c6f063289) with Apple Clang:

    CFLAGS="-O2 -arch arm64 -mmacosx-version-min=13.0" ./configure --enable-static --disable-shared \
      --without-zlib --without-png --without-harfbuzz --without-brotli --without-bzip2
    make
