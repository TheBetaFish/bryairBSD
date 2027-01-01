#!/usr/bin/env python3
# SPDX-License-Identifier: 0BSD
"""Checks src/crypto/bryair_ec.c of usr.sbin/wpa, on Linux too: wpa's own tests with
the vectors of IEEE 802.11, two sides that connect with WPA3 in every group, and the
numbers against Python's."""
import os, random, subprocess, sys, tempfile

top = os.path.realpath(os.path.join(os.path.dirname(__file__), '../../..'))
src, net = top + '/contrib/wpa/src', top + '/usr.bin/bryair/net'
files = '''common: common_module_tests sae dragonfly ieee802_11_common wpa_common gas
crypto: crypto_internal crypto_internal-cipher crypto_internal-modexp crypto_internal-rsa
 random aes-siv aes-unwrap aes-wrap aes-internal aes-internal-dec aes-internal-enc aes-cbc
 aes-ctr aes-omac1 aes-encblock des-internal md4-internal md5 md5-internal rc4 sha1-internal
 sha1-pbkdf2 sha1 sha1-prf sha1-tlsprf sha256 sha256-internal sha256-prf sha256-kdf
 sha256-tlsprf sha384 sha384-internal sha384-prf sha384-kdf sha384-tlsprf sha512
 sha512-internal sha512-prf sha512-kdf dh_group5 dh_groups
tls: asn1 bignum pkcs1 pkcs5 pkcs8 rsa x509v3
utils: common wpabuf wpa_debug os_unix bitfield eloop base64'''
flags = '''MODULE_TESTS SAE ECC SHA256 SHA384 SHA512 HMAC_SHA256_KDF HMAC_SHA384_KDF
HMAC_SHA512_KDF INTERNAL_SHA256 INTERNAL_SHA384 INTERNAL_SHA512 CRYPTO_INTERNAL
INTERNAL_LIBTOMMATH IEEE80211R TLSV12'''.split()
all_files, folder = [], ''
for w in files.split():
    if w[-1] == ':':
        folder = w[:-1]
    else:
        all_files.append(f'{src}/{folder}/{w}.c')
os.environ['ASAN_OPTIONS'] = 'detect_leaks=0'
hexed = lambda a: a.to_bytes(max(1, (a.bit_length() + 7) // 8), 'big').hex()
shown = lambda a: hexed(a) if a else ''

with tempfile.TemporaryDirectory() as d:
    tool = d + '/wpa3'
    subprocess.run(['gcc', '-w', '-O2', '-fsanitize=address,undefined', '-D_GNU_SOURCE',
        '-DALL_DH_GROUPS', *('-DCONFIG_' + f for f in flags), '-I' + src,
        '-I' + src + '/utils', '-I' + src + '/crypto', '-I' + net, '-o', tool,
        os.path.dirname(os.path.realpath(__file__)) + '/wpa3.c', *all_files,
        top + '/usr.sbin/wpa/src/crypto/bryair_ec.c',
        *(f'{net}/{n}.c' for n in ('base', 'big', 'hash', 'nist'))], check=True)
    bad = 0
    said = subprocess.run([tool], capture_output=True, text=True).stdout
    for line in said.splitlines():
        # wpa itself has no WPA3 with groups 17 and 18.
        want = '-2' if line.split()[:2] in (['group', '17'], ['group', '18']) else '0'
        bad += line.split()[-1] != want
    print(said, end='')
    bad += said.count('\n') != 15

    primes = [2**255 - 19, 2**521 - 1, 2**127 - 1,
        0xffffffff00000001000000000000000000000000ffffffffffffffffffffffff]
    tries = []
    for _ in range(400):
        p = random.choice(primes)
        tries.append((random.choice([random.getrandbits(random.choice([1, 60, 64, 256,
            1024])), p, 0, 1, random.randrange(p)]),
            random.randrange(1, 2**random.choice([1, 64, 200, 521])), p))
    got = subprocess.run([tool, 'numbers'], capture_output=True, text=True,
        input=''.join(' '.join(map(hexed, t)) + '\n' for t in tries)).stdout.split('\n')
    wrong = 0
    for (a, b, p), line in zip(tries, got):
        sign = pow(a, (p - 1) // 2, p)
        wrong += line.split(' ') != [shown(a + b), 'no' if a < b else shown(a - b),
            shown(a % p), shown(a // b), shown((a + b) % p), shown(a * b % p),
            shown(pow(a, b, p)), 'no' if a % p == 0 else shown(pow(a, -1, p)),
            shown(a >> 67), str(-1 if sign == p - 1 else sign), str((a > b) - (a < b))]
    print(f'{len(tries)} numbers, {wrong} wrong')
sys.exit(1 if bad or wrong else 0)
