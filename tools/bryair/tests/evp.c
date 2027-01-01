/* SPDX-License-Identifier: 0BSD */
/* For evp.py: does things with keys the way OpenSSH and libfido2 do. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <openssl/evp.h>

#define NEED(x) do {							\
	if (!(x)) {							\
		printf("line %d: %s: %s\n", __LINE__, #x,		\
		    ERR_reason_error_string(ERR_peek_last_error()));	\
		exit(1);						\
	}								\
} while (0)

static int
ask(char *buf, int size, int writing, void *also)
{
	(void)writing;
	if (!also || (int)strlen(also) > size)
		return -1;
	memcpy(buf, also, strlen(also));
	return (int)strlen(also);
}

static BIO *
file(const char *name)
{
	static char buf[1 << 20];
	FILE *f = fopen(name, "r");
	size_t n;

	NEED(f);
	n = fread(buf, 1, sizeof(buf), f);
	fclose(f);
	return BIO_new_mem_buf(buf, (int)n);
}

static void
save(const char *dir, const char *name, BIO *b)
{
	char path[500], *p;
	long n = BIO_get_mem_data(b, &p);
	FILE *f;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	NEED(f = fopen(path, "w"));
	NEED(n == 0 || fwrite(p, 1, (size_t)n, f) == (size_t)n);
	fclose(f);
	BIO_free(b);
}

static FILE *
in(const char *dir, const char *name, const char *how)
{
	char path[500];
	FILE *f;

	snprintf(path, sizeof(path), "%s/%s", dir, name);
	NEED(f = fopen(path, how));
	return f;
}

static const EVP_MD *
md_of(EVP_PKEY *k)
{
	return EVP_PKEY_id(k) == EVP_PKEY_ED25519 ? NULL :
	    EVP_PKEY_bits(k) == 521 ? EVP_sha512() :
	    EVP_PKEY_bits(k) == 384 ? EVP_sha384() : EVP_sha256();
}

/* Reads a key, writes it in each way, signs a text, checks it, and checks another. */
static void
key(const char *name, const char *word, const char *dir)
{
	BIO *b = file(name);
	EVP_PKEY *k = PEM_read_bio_PrivateKey(b, NULL, ask, (void *)(uintptr_t)word), *k2;
	EVP_MD_CTX *c;
	const EVP_CIPHER *t;
	unsigned char sig[3000];
	size_t n;
	FILE *f;

	BIO_free(b);
	if (!k) {
		printf("no: %s\n", ERR_reason_error_string(ERR_peek_last_error()));
		return;
	}
	for (int sealed = 0; sealed < 2; sealed++) {
		t = sealed ? EVP_aes_128_cbc() : NULL;
		b = BIO_new(BIO_s_mem());
		NEED(PEM_write_bio_PrivateKey(b, k, t, (unsigned char *)"secret", 6,
		    NULL, NULL));
		save(dir, sealed ? "new.sealed" : "new", b);
		b = BIO_new(BIO_s_mem());
		if (EVP_PKEY_id(k) == EVP_PKEY_RSA)
			NEED(PEM_write_bio_RSAPrivateKey(b, EVP_PKEY_get0_RSA(k), t,
			    (unsigned char *)"secret", 6, NULL, NULL));
		else if (EVP_PKEY_id(k) == EVP_PKEY_EC)
			NEED(PEM_write_bio_ECPrivateKey(b, EVP_PKEY_get0_EC_KEY(k), t,
			    (unsigned char *)"secret", 6, NULL, NULL));
		save(dir, sealed ? "old.sealed" : "old", b);
	}
	f = in(dir, "open", "w");
	if (EVP_PKEY_id(k) == EVP_PKEY_RSA)
		NEED(PEM_write_RSA_PUBKEY(f, EVP_PKEY_get0_RSA(k)));
	else if (EVP_PKEY_id(k) == EVP_PKEY_EC)
		NEED(PEM_write_EC_PUBKEY(f, EVP_PKEY_get0_EC_KEY(k)));
	fclose(f);
	if (EVP_PKEY_id(k) != EVP_PKEY_ED25519) {
		f = in(dir, "open", "r");
		NEED(k2 = PEM_read_PUBKEY(f, NULL, NULL, NULL));
		fclose(f);
		NEED(EVP_PKEY_cmp(k, k2) == 1);
		EVP_PKEY_free(k2);
	}
	NEED(c = EVP_MD_CTX_new());
	NEED(EVP_DigestSignInit(c, NULL, md_of(k), NULL, k) == 1);
	n = (size_t)EVP_PKEY_size(k);
	if (EVP_DigestSign(c, sig, &n, (const unsigned char *)"hello", 5) != 1) {
		puts("no: it can't sign");
		exit(0);
	}
	EVP_MD_CTX_free(c);
	f = in(dir, "sig", "w");
	fwrite(sig, 1, n, f);
	fclose(f);
	for (int bad = 0; bad < 2; bad++) {
		NEED(c = EVP_MD_CTX_new());
		NEED(EVP_DigestVerifyInit(c, NULL, md_of(k), NULL, k) == 1);
		sig[n / 2] ^= bad;
		NEED(EVP_DigestVerify(c, sig, n, (const unsigned char *)"hello", 5) ==
		    !bad);
		EVP_MD_CTX_free(c);
	}
	printf("%d bits\n", EVP_PKEY_bits(k));
	EVP_PKEY_free(k);
}

/* Is there one in the certificate, and does the signature fit? */
static void
cert(const char *name, const char *sig_name)
{
	BIO *b = file(name);
	X509 *x = d2i_X509_bio(b, NULL);
	static unsigned char sig[5000];
	EVP_MD_CTX *c = EVP_MD_CTX_new();
	EVP_PKEY *k;
	FILE *f = fopen(sig_name, "r");
	size_t n;

	NEED(x && f);
	n = fread(sig, 1, sizeof(sig), f);
	fclose(f);
	k = X509_get_pubkey(x);
	NEED(EVP_DigestVerifyInit(c, NULL, md_of(k), NULL, k) == 1);
	printf("%d\n", EVP_DigestVerify(c, sig, n, (const unsigned char *)"hello", 5));
	EVP_MD_CTX_free(c);
	EVP_PKEY_free(k);
	X509_free(x);
	BIO_free(b);
}

/* Diffie-Hellman with both sides here, HKDF, and GCM with the counting nonce */
static void
others(void)
{
	static const char prime[] = "FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD129024E"
	    "088A67CC74020BBEA63B139B22514A08798E3404DDEF9519B3CD3A431B302B0A6DF25F14374FE1"
	    "356D6D51C245E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7EDEE386BFB5A899FA5AE"
	    "9F24117C4B1FE649286651ECE65381FFFFFFFFFFFFFFFF";
	unsigned char got[2][128], text[100], sealed[100], tag[16], iv[12] = { 9 },
	    last[1], key_[32] = { 1 }, nonce[12];
	const BIGNUM *open;
	EVP_CIPHER_CTX *c[2];
	EVP_PKEY_CTX *p;
	EVP_PKEY *k[2] = { NULL, NULL };
	DH *d[2];
	BIGNUM *a, *g;
	size_t n;
	int i, r;

	for (i = 0; i < 2; i++) {
		d[i] = DH_new();
		a = g = NULL;
		NEED(BN_hex2bn(&a, prime) == 256 && BN_hex2bn(&g, "2") == 1);
		NEED(DH_set0_pqg(d[i], a, NULL, g));
		NEED(DH_set_length(d[i], 256) && DH_generate_key(d[i]));
	}
	for (i = 0; i < 2; i++) {
		DH_get0_key(d[!i], &open, NULL);
		NEED(DH_compute_key(got[i], open, d[i]) == DH_size(d[i]));
	}
	NEED(!memcmp(got[0], got[1], sizeof(got[0])));
	NEED(DH_compute_key(got[0], BN_value_one(), d[0]) == -1);
	DH_free(d[0]);
	DH_free(d[1]);

	for (i = 0; i < 2; i++) {
		NEED(p = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, NULL));
		NEED(EVP_PKEY_keygen_init(p) > 0 &&
		    EVP_PKEY_CTX_set_ec_paramgen_curve_nid(p, NID_secp521r1) > 0);
		NEED(EVP_PKEY_keygen(p, &k[i]) > 0);
		EVP_PKEY_CTX_free(p);
	}
	for (i = 0; i < 2; i++) {
		NEED(p = EVP_PKEY_CTX_new(k[i], NULL));
		NEED(EVP_PKEY_derive_init(p) > 0 && EVP_PKEY_derive_set_peer(p, k[!i]) > 0);
		NEED(EVP_PKEY_derive(p, NULL, &n) > 0 && n == 66);
		NEED(EVP_PKEY_derive(p, got[i], &n) > 0 && n == 66);
		EVP_PKEY_CTX_free(p);
	}
	NEED(!memcmp(got[0], got[1], 66));
	EVP_PKEY_free(k[0]);
	EVP_PKEY_free(k[1]);

	k[0] = NULL;
	NEED(p = EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, NULL));
	NEED(EVP_PKEY_keygen_init(p) > 0 && EVP_PKEY_keygen(p, &k[0]) > 0);
	EVP_PKEY_CTX_free(p);
	n = 32;
	NEED(EVP_PKEY_get_raw_private_key(k[0], got[0], &n) && n == 32);
	NEED(k[1] = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, got[0], n));
	NEED(EVP_PKEY_get_raw_public_key(k[0], got[0], &n) &&
	    EVP_PKEY_get_raw_public_key(k[1], got[1], &n) && n == 32);
	NEED(!memcmp(got[0], got[1], 32));
	EVP_PKEY_free(k[0]);
	EVP_PKEY_free(k[1]);

	for (i = 0; i < 2; i++) {
		c[i] = EVP_CIPHER_CTX_new();
		NEED(EVP_CipherInit(c[i], EVP_aes_256_gcm(), key_, iv, !i));
		NEED(EVP_CIPHER_CTX_ctrl(c[i], EVP_CTRL_GCM_SET_IV_FIXED, -1, iv) > 0);
	}
	memset(text, 'x', sizeof(text));
	for (i = 0; i < 600; i++) {
		unsigned size = (unsigned)i % 100;

		NEED(EVP_CIPHER_CTX_ctrl(c[0], EVP_CTRL_GCM_IV_GEN, 1, last) > 0);
		NEED(EVP_Cipher(c[0], NULL, text, 4) >= 0);
		NEED(EVP_Cipher(c[0], sealed, text, size) >= 0);
		NEED(EVP_Cipher(c[0], NULL, NULL, 0) >= 0);
		NEED(EVP_CIPHER_CTX_ctrl(c[0], EVP_CTRL_GCM_GET_TAG, 16, tag) > 0);
		tag[3] ^= i % 7 == 0;
		NEED(EVP_CIPHER_CTX_ctrl(c[1], EVP_CTRL_GCM_IV_GEN, 1, last) > 0);
		NEED(EVP_CIPHER_CTX_ctrl(c[1], EVP_CTRL_GCM_SET_TAG, 16, tag) > 0);
		NEED(EVP_Cipher(c[1], NULL, text, 4) >= 0);
		NEED(EVP_Cipher(c[1], sealed, sealed, size) >= 0);
		r = EVP_Cipher(c[1], NULL, NULL, 0);
		NEED((r >= 0) == (i % 7 != 0));
		NEED(r < 0 || !memcmp(sealed, text, size));
	}
	NEED(EVP_CIPHER_CTX_ctrl(c[0], EVP_CTRL_GCM_IV_GEN, 12, nonce) > 0);
	NEED(nonce[0] == 9 && nonce[10] == 2 && nonce[11] == 88);
	EVP_CIPHER_CTX_free(c[0]);
	EVP_CIPHER_CTX_free(c[1]);

	/* RFC 5869, A.1 */
	memset(text, 0x0b, 22);
	for (i = 0; i < 13; i++)
		sealed[i] = (unsigned char)i;
	memcpy(iv, "\xf0\xf1\xf2\xf3\xf4\xf5\xf6\xf7\xf8\xf9", 10);
	NEED(p = EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF, NULL));
	NEED(EVP_PKEY_derive_init(p) > 0 && EVP_PKEY_CTX_set_hkdf_md(p, EVP_sha256()) > 0);
	NEED(EVP_PKEY_CTX_set1_hkdf_salt(p, sealed, 13) > 0);
	NEED(EVP_PKEY_CTX_set1_hkdf_key(p, text, 22) > 0);
	NEED(EVP_PKEY_CTX_add1_hkdf_info(p, iv, 10) > 0);
	n = 42;
	NEED(EVP_PKEY_derive(p, got[0], &n) > 0);
	NEED(!memcmp(got[0], "\x3c\xb2\x5f\x25\xfa\xac\xd5\x7a\x90\x43\x4f\x64\xd0\x36"
	    "\x2f\x2a\x2d\x2d\x0a\x90\xcf\x1a\x5a\x4c\x5d\xb0\x2d\x56\xec\xc4\xc5\xbf"
	    "\x34\x00\x72\x08\xd5\xb8\x87\x18\x58\x65", 42));
	EVP_PKEY_CTX_free(p);
	puts("fine");
}

/* The numbers that looking for new Diffie-Hellman primes needs */
static void
numbers(const char *x, const char *y)
{
	BIGNUM *a = NULL, *b = NULL, *r = BN_new(), *t = BN_new();
	char *s;

	NEED(BN_hex2bn(&a, x) && BN_hex2bn(&b, y));
#define SAY(what, v) printf("%s %s\n", what, s = BN_bn2hex(v)), free(s)
	BN_add(r, a, b);
	SAY("add", r);
	BN_sub(r, a, b);
	SAY("sub", r);
	BN_sub(r, b, a);
	SAY("bus", r);
	BN_div(t, r, a, b, NULL);
	SAY("div", t);
	SAY("mod", r);
	BN_mod(r, a, b, NULL);
	SAY("mod", r);
	BN_lshift(r, a, 77);
	SAY("left", r);
	BN_rshift(r, a, 77);
	SAY("right", r);
	BN_rshift(r, a, 64);
	SAY("right", r);
	printf("word %lu\n", BN_mod_word(a, 1000003));
	printf("cmp %d %d %d\n", BN_cmp(a, b), BN_cmp(b, a), BN_cmp(a, a));
	printf("bits %d\n", BN_num_bits(a));
	BN_print_fp(stdout, a);
	puts("");
	BN_free(a);
	BN_free(b);
	BN_free(r);
	BN_free(t);
}

int
main(int argc, char **argv)
{
	if (argc == 5 && !strcmp(argv[1], "key"))
		key(argv[2], *argv[3] ? argv[3] : NULL, argv[4]);
	else if (argc == 4 && !strcmp(argv[1], "cert"))
		cert(argv[2], argv[3]);
	else if (argc == 4 && !strcmp(argv[1], "numbers"))
		numbers(argv[2], argv[3]);
	else
		others();
	return 0;
}
