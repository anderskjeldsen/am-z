# am-z

Thin AmLang bindings for [zlib](https://zlib.net) — RFC 1950 inflate/deflate
plus the two checksums (CRC-32, Adler-32) that ship in zlib's public API.

The motivating use case is git: packfile object decompression and
loose-object compression. The interface is single-shot — hand it a buffer,
get a buffer back — because every consumer so far knows the bounds of what
it's decompressing up front. A streaming variant can be layered on top
later without disturbing the existing API.

## API

```amlang
namespace Am.Z {
    native class Zlib {
        // Inflate input[offset..offset+length] into a fresh
        // UByte[expectedOutputSize]. Sets consumedOut[0] to the number of
        // input bytes read so callers can step past the stream.
        static native fun inflate(input: UByte[],
                                  offset: Int,
                                  length: Int,
                                  expectedOutputSize: Int,
                                  consumedOut: Int[]): UByte[]

        // Compress at default level — output round-trips through inflate.
        static native fun deflate(input: UByte[]): UByte[]

        static native fun crc32(data: UByte[]): UInt
        static native fun adler32(data: UByte[]): UInt
    }
}
```

## Platform notes

- libc-derived platforms (linux, macOS, MorphOS, AROS) link `-lz` against
  the system zlib.
- AmigaOS m68k uses the zlib that ships with the `amiga-gcc` toolchain
  sysroot. No special init — zlib is pure C.

## Build

```
make build              # auto-detect host
make build-linux-x64
make build-amigaos      # via amiga-gcc Docker image
make build-macos-arm
```
