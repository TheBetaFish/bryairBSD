# Getting things from the network, without FreeBSD's libraries

What OpenSSL, zlib and libfetch were used for, as our own 0BSD code. Programs here compile
the files in, and then need nothing but the C library. These use them:

- `update`, `fetch`, `pkg` and `certctl`, and `root` for its hash
- `lib/libbryaircrypto`, with which SSH and security keys work
- `lib/geom/eli` for encrypted disks, `lib/libarchive` for zip files with a password, and
  `usr.sbin/wpa` for WPA3

| Files | What |
| --- | --- |
| `tls.c`, `cert.c` | Encrypted connections, TLS 1.3 and 1.2, and whether a server is who it says |
| `cipher.c`, `public.c`, `hash.c` | The calculating for them: AES, ChaCha20, X25519, P-256, P-384, RSA, SHA-2, and MD5 and SHA-1 for old things |
| `big.c`, `nist.c`, `rsa.c` | Long numbers, and with them what has a secret: keys and signatures with P-256, P-384, P-521 and RSA, in the same time whatever the secret is |
| `inflate.c` | Unpacking gzip and zlib |
| `base.c`, `url.c` | Growing text, and addresses |
| `sign.c` | Signatures with Ed25519, and the files with their keys |
| `http.c` | Getting a file from a web server, also from its middle on |

All but `big.c`, `nist.c`, `rsa.c`, `sign.c` and `http.c` are from [bryBrowser](https://github.com/TheBetaFish/bryBrowser), as
of its commit `aa03ee8`. To take newer ones, copy them over these. What's different here:

- `cert.c` does without threads, as the programs here have none.
- `hash.c` is faster, and has MD5 and SHA-1, too.
- `cipher.c` can also take the key and the signature of a part separately, as SSH does.
- No message says "bryBrowser".

`net.py`, `keys.py`, `evp.py`, `wpa3.py` and `fetch.sh` in `tools/bryair/tests` test it on
Linux, and compare with the `openssl` program. Nothing here is from OpenSSL's source: it's made from
the standards, and from what OpenSSL's manual says and its program does. The
code is young, and nobody from outside has checked it. For updates, the encryption isn't what
they're trusted by: that's the signature, over what all files have to be.
