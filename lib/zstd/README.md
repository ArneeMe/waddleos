Zstandard 1.5.6, decompression only, as one file. Made from the zstd sources with
`python3 build/single_file_libs/combine.py -r ../../lib -x legacy/zstd_legacy.h -o zstddeclib.c zstddeclib-in.c`.
`zstd.h` and `zstd_errors.h` are copied from `lib/`. BSD licence (LICENSE). Used to read
Kiwix ZIM files (src/apps/wiki).
