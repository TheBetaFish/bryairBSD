# Getting things from the network, without FreeBSD's libraries

What OpenSSL, zlib and libfetch were used for, as our own 0BSD code. Programs here compile
the files in, and then need nothing but the C library. `update` uses all
of them, and `root` uses `hash.c`.

| Files | What |
| --- | --- |
| `tls.c`, `cert.c` | Encrypted connections, TLS 1.3 and 1.2, and whether a server is who it says |
| `cipher.c`, `public.c`, `hash.c` | The calculating for them: AES, ChaCha20, X25519, P-256, P-384, RSA, SHA-2 |
| `inflate.c` | Unpacking gzip and zlib |
| `base.c`, `url.c` | Growing text, and addresses |
| `sign.c` | Signatures with Ed25519, and the files with their keys |
| `http.c` | Getting a file from a web server, also from its middle on |

All but the last two are from [bryBrowser](https://github.com/TheBetaFish/bryBrowser), as
of its commit `aa03ee8`. To take newer ones, copy them over these. Only three things
are different here: `cert.c` does without threads, as the programs here have none, `hash.c` is
faster, and no message says "bryBrowser".

`tools/bryair/tests/net.py` tests it on Linux, and compares with the `openssl` program. The
code is young, and nobody from outside has checked it. For updates, the encryption isn't what
they're trusted by: that's the signature, over what all files have to be.
