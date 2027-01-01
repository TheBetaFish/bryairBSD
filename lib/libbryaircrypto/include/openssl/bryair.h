/* SPDX-License-Identifier: 0BSD */
/* What programs that were written for OpenSSL find instead of it: the functions
 * that OpenSSH and libfido2 use, as its manual has them, and none of its code.
 * Nothing else should use this: new programs are better off with
 * usr.bin/bryair/net. In the library all of them have names of their own, so that
 * a program can have the real one loaded, too. */
#ifndef OPENSSL_BRYAIR_H
#define OPENSSL_BRYAIR_H

#include <sys/types.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <openssl/names.h>

#define OPENSSL_VERSION_NUMBER	0x30000000L
#define OPENSSL_VERSION		0
#define OPENSSL_VERSION_TEXT	"bryairBSD crypto"
#define OPENSSL_NO_DES
#define OPENSSL_NO_ENGINE
#define OPENSSL_free(p)		free(p)

typedef struct bn BIGNUM;
typedef struct bn_ctx BN_CTX;
typedef struct bn_gencb BN_GENCB;
typedef struct bn_blinding BN_BLINDING;
typedef struct rsa_key RSA;
typedef struct dh_key DH;
typedef struct ec_group EC_GROUP;
typedef struct ec_point EC_POINT;
typedef struct ec_key EC_KEY;
typedef struct ecdsa_sig ECDSA_SIG;
typedef struct pkey EVP_PKEY;
typedef struct pkey_ctx EVP_PKEY_CTX;
typedef struct md EVP_MD;
typedef struct md_ctx EVP_MD_CTX;
typedef struct cipher_type EVP_CIPHER;
typedef struct cipher_ctx EVP_CIPHER_CTX;
typedef struct hmac_ctx_ HMAC_CTX;
typedef struct bio BIO;
typedef struct bio_method BIO_METHOD;
typedef struct x509 X509;
typedef struct x509_name X509_NAME;
typedef struct octets ASN1_OCTET_STRING;
typedef struct engine ENGINE;
typedef struct init_settings OPENSSL_INIT_SETTINGS;
typedef int pem_password_cb(char *buf, int size, int writing, void *also);

/* ---- The library itself ---- */

#define OPENSSL_INIT_LOAD_CRYPTO_STRINGS	1
#define OPENSSL_INIT_ADD_ALL_CIPHERS		2
#define OPENSSL_INIT_ADD_ALL_DIGESTS		4
#define OPENSSL_INIT_LOAD_CONFIG		8

int OPENSSL_init_crypto(uint64_t what, const OPENSSL_INIT_SETTINGS *s);
const char *OpenSSL_version(int what);
unsigned long OpenSSL_version_num(void);

int RAND_bytes(unsigned char *p, int n);
int RAND_poll(void);
int RAND_status(void);
void RAND_seed(const void *p, int n);

/* ---- Mistakes ---- */

enum { ERR_LIB_PEM = 1, ERR_LIB_EVP, ERR_LIB_ASN1, ERR_LIB_OTHER };
enum { PEM_R_BAD_PASSWORD_READ = 1, PEM_R_BAD_DECRYPT, PEM_R_NO_START_LINE,
    EVP_R_DECODE_ERROR, EVP_R_UNSUPPORTED, EVP_R_BAD_VALUE, EVP_R_NO_MEMORY };
#define PEM_R_BAD_PASSWORD_READ	PEM_R_BAD_PASSWORD_READ
#define PEM_R_BAD_DECRYPT	PEM_R_BAD_DECRYPT
#define ERR_GET_LIB(e)		((int)((e) >> 8 & 255))
#define ERR_GET_REASON(e)	((int)((e) & 255))
#define ERR_TXT_STRING		2

unsigned long ERR_get_error(void);
unsigned long ERR_peek_error(void);
unsigned long ERR_peek_last_error(void);
unsigned long ERR_get_error_line_data(const char **file, int *line,
    const char **data, int *flags);
char *ERR_error_string(unsigned long e, char *buf);
void ERR_error_string_n(unsigned long e, char *buf, size_t n);
const char *ERR_reason_error_string(unsigned long e);

/* ---- Numbers ---- */

#define BN_FLG_CONSTTIME	4

BIGNUM *BN_new(void);
void BN_free(BIGNUM *a);
void BN_clear_free(BIGNUM *a);
BIGNUM *BN_dup(const BIGNUM *a);
BIGNUM *BN_copy(BIGNUM *to, const BIGNUM *a);
BN_CTX *BN_CTX_new(void);
void BN_CTX_free(BN_CTX *c);
void BN_CTX_start(BN_CTX *c);
void BN_CTX_end(BN_CTX *c);
BIGNUM *BN_CTX_get(BN_CTX *c);
void BN_set_flags(BIGNUM *a, int flags);
const BIGNUM *BN_value_one(void);
int BN_set_word(BIGNUM *a, unsigned long w);
int BN_add_word(BIGNUM *a, unsigned long w);
unsigned long BN_mod_word(const BIGNUM *a, unsigned long w);
int BN_add(BIGNUM *r, const BIGNUM *a, const BIGNUM *b);
int BN_sub(BIGNUM *r, const BIGNUM *a, const BIGNUM *b);
int BN_div(BIGNUM *times, BIGNUM *rest, const BIGNUM *a, const BIGNUM *by,
    BN_CTX *c);
int BN_lshift(BIGNUM *r, const BIGNUM *a, int n);
int BN_rshift(BIGNUM *r, const BIGNUM *a, int n);
int BN_cmp(const BIGNUM *a, const BIGNUM *b);
int BN_num_bits(const BIGNUM *a);
int BN_is_bit_set(const BIGNUM *a, int n);
int BN_set_bit(BIGNUM *a, int n);
int BN_is_negative(const BIGNUM *a);
int BN_is_one(const BIGNUM *a);
BIGNUM *BN_bin2bn(const unsigned char *p, int n, BIGNUM *r);
int BN_bn2bin(const BIGNUM *a, unsigned char *p);
int BN_hex2bn(BIGNUM **a, const char *s);
char *BN_bn2hex(const BIGNUM *a);
int BN_print_fp(FILE *f, const BIGNUM *a);
int BN_rand(BIGNUM *r, int bits, int top, int bottom);
int BN_is_prime_ex(const BIGNUM *a, int checks, BN_CTX *c, BN_GENCB *cb);
#define BN_num_bytes(a)		((BN_num_bits(a) + 7) / 8)
#define BN_mod(r, a, m, c)	BN_div(NULL, r, a, m, c)

/* ---- RSA ---- */

#define RSA_F4			0x10001L
#define RSA_PKCS1_PADDING	1
#define OPENSSL_RSA_MAX_MODULUS_BITS	16384

RSA *RSA_new(void);
void RSA_free(RSA *r);
RSA *RSAPublicKey_dup(const RSA *r);
int RSA_bits(const RSA *r);
int RSA_blinding_on(RSA *r, BN_CTX *c);
/* All of these take the numbers over. */
int RSA_set0_key(RSA *r, BIGNUM *n, BIGNUM *e, BIGNUM *d);
int RSA_set0_factors(RSA *r, BIGNUM *p, BIGNUM *q);
int RSA_set0_crt_params(RSA *r, BIGNUM *dmp1, BIGNUM *dmq1, BIGNUM *iqmp);
void RSA_get0_key(const RSA *r, const BIGNUM **n, const BIGNUM **e,
    const BIGNUM **d);
void RSA_get0_factors(const RSA *r, const BIGNUM **p, const BIGNUM **q);
void RSA_get0_crt_params(const RSA *r, const BIGNUM **dmp1, const BIGNUM **dmq1,
    const BIGNUM **iqmp);

/* ---- Diffie and Hellman's way ---- */

DH *DH_new(void);
void DH_free(DH *d);
int DH_set0_pqg(DH *d, BIGNUM *p, BIGNUM *q, BIGNUM *g);
void DH_get0_pqg(const DH *d, const BIGNUM **p, const BIGNUM **q, const BIGNUM **g);
void DH_get0_key(const DH *d, const BIGNUM **open, const BIGNUM **secret);
int DH_set_length(DH *d, long bits);
int DH_size(const DH *d);
int DH_generate_key(DH *d);
int DH_compute_key(unsigned char *out, const BIGNUM *theirs, DH *d);

/* ---- Curves ---- */

enum { NID_undef, NID_X9_62_prime256v1 = 415, NID_secp384r1 = 715,
    NID_secp521r1 = 716 };
#define OPENSSL_EC_NAMED_CURVE	1
typedef enum { POINT_CONVERSION_COMPRESSED = 2, POINT_CONVERSION_UNCOMPRESSED = 4 }
    point_conversion_form_t;

EC_GROUP *EC_GROUP_new_by_curve_name(int nid);
void EC_GROUP_free(EC_GROUP *g);
int EC_GROUP_cmp(const EC_GROUP *a, const EC_GROUP *b, BN_CTX *c);
int EC_GROUP_get_curve_name(const EC_GROUP *g);
int EC_GROUP_get_degree(const EC_GROUP *g);
int EC_GROUP_get_order(const EC_GROUP *g, BIGNUM *r, BN_CTX *c);
int EC_GROUP_get_cofactor(const EC_GROUP *g, BIGNUM *r, BN_CTX *c);
void EC_GROUP_set_asn1_flag(EC_GROUP *g, int flag);
EC_GROUP *d2i_ECPKParameters(EC_GROUP **to, const unsigned char **p, long n);
EC_POINT *EC_POINT_new(const EC_GROUP *g);
void EC_POINT_free(EC_POINT *p);
void EC_POINT_clear_free(EC_POINT *p);
int EC_POINT_is_at_infinity(const EC_GROUP *g, const EC_POINT *p);
int EC_POINT_is_on_curve(const EC_GROUP *g, const EC_POINT *p, BN_CTX *c);
int EC_POINT_mul(const EC_GROUP *g, EC_POINT *r, const BIGNUM *n,
    const EC_POINT *q, const BIGNUM *m, BN_CTX *c);
int EC_POINT_oct2point(const EC_GROUP *g, EC_POINT *p, const unsigned char *from,
    size_t n, BN_CTX *c);
size_t EC_POINT_point2oct(const EC_GROUP *g, const EC_POINT *p,
    point_conversion_form_t form, unsigned char *to, size_t n, BN_CTX *c);
int EC_POINT_get_affine_coordinates(const EC_GROUP *g, const EC_POINT *p, BIGNUM *x,
    BIGNUM *y, BN_CTX *c);
int EC_POINT_set_affine_coordinates(const EC_GROUP *g, EC_POINT *p, const BIGNUM *x,
    const BIGNUM *y, BN_CTX *c);
#define EC_POINT_get_affine_coordinates_GFp	EC_POINT_get_affine_coordinates
#define EC_POINT_set_affine_coordinates_GFp	EC_POINT_set_affine_coordinates
EC_KEY *EC_KEY_new(void);
EC_KEY *EC_KEY_new_by_curve_name(int nid);
EC_KEY *EC_KEY_dup(const EC_KEY *k);
void EC_KEY_free(EC_KEY *k);
int EC_KEY_generate_key(EC_KEY *k);
const EC_GROUP *EC_KEY_get0_group(const EC_KEY *k);
int EC_KEY_set_group(EC_KEY *k, const EC_GROUP *g);
const BIGNUM *EC_KEY_get0_private_key(const EC_KEY *k);
int EC_KEY_set_private_key(EC_KEY *k, const BIGNUM *d);
const EC_POINT *EC_KEY_get0_public_key(const EC_KEY *k);
int EC_KEY_set_public_key(EC_KEY *k, const EC_POINT *p);
EC_KEY *o2i_ECPublicKey(EC_KEY **k, const unsigned char **p, long n);
int ECDH_compute_key(void *out, size_t n, const EC_POINT *theirs, const EC_KEY *k,
    void *(*kdf)(const void *in, size_t in_n, void *out, size_t *out_n));
ECDSA_SIG *ECDSA_SIG_new(void);
void ECDSA_SIG_free(ECDSA_SIG *s);
void ECDSA_SIG_get0(const ECDSA_SIG *s, const BIGNUM **r, const BIGNUM **t);
int ECDSA_SIG_set0(ECDSA_SIG *s, BIGNUM *r, BIGNUM *t);
ECDSA_SIG *d2i_ECDSA_SIG(ECDSA_SIG **to, const unsigned char **p, long n);
int i2d_ECDSA_SIG(const ECDSA_SIG *s, unsigned char **p);

/* ---- Hashes ---- */

enum { MD5_DIGEST_LENGTH = 16, SHA_DIGEST_LENGTH = 20, SHA256_DIGEST_LENGTH = 32,
    SHA384_DIGEST_LENGTH = 48, SHA512_DIGEST_LENGTH = 64, EVP_MAX_MD_SIZE = 64 };
#define SHA256_DIGEST_LENGTH	SHA256_DIGEST_LENGTH

const EVP_MD *EVP_md5(void);
const EVP_MD *EVP_sha1(void);
const EVP_MD *EVP_sha256(void);
const EVP_MD *EVP_sha384(void);
const EVP_MD *EVP_sha512(void);
EVP_MD *EVP_MD_meth_dup(const EVP_MD *m);
void EVP_MD_meth_free(EVP_MD *m);
int EVP_MD_get_block_size(const EVP_MD *m);
EVP_MD_CTX *EVP_MD_CTX_new(void);
void EVP_MD_CTX_free(EVP_MD_CTX *c);
int EVP_MD_CTX_copy_ex(EVP_MD_CTX *to, const EVP_MD_CTX *c);
const EVP_MD *EVP_MD_CTX_get0_md(const EVP_MD_CTX *c);
int EVP_DigestInit_ex(EVP_MD_CTX *c, const EVP_MD *m, ENGINE *e);
int EVP_DigestUpdate(EVP_MD_CTX *c, const void *p, size_t n);
int EVP_DigestFinal_ex(EVP_MD_CTX *c, unsigned char *out, unsigned int *n);
int EVP_Digest(const void *p, size_t n, unsigned char *out, unsigned int *out_n,
    const EVP_MD *m, ENGINE *e);
#define EVP_MD_block_size	EVP_MD_get_block_size
#define EVP_MD_CTX_block_size(c)	EVP_MD_get_block_size(EVP_MD_CTX_get0_md(c))
unsigned char *SHA1(const unsigned char *p, size_t n, unsigned char *out);
unsigned char *SHA256(const unsigned char *p, size_t n, unsigned char *out);
HMAC_CTX *HMAC_CTX_new(void);
void HMAC_CTX_free(HMAC_CTX *c);
int HMAC_Init_ex(HMAC_CTX *c, const void *key, int n, const EVP_MD *m, ENGINE *e);
int HMAC_Update(HMAC_CTX *c, const unsigned char *p, size_t n);
int HMAC_Final(HMAC_CTX *c, unsigned char *out, unsigned int *n);
unsigned char *HMAC(const EVP_MD *m, const void *key, int key_n,
    const unsigned char *p, size_t n, unsigned char *out, unsigned int *out_n);

/* ---- Ciphers ---- */

enum { EVP_MAX_IV_LENGTH = 16, EVP_MAX_KEY_LENGTH = 64, AES_BLOCK_SIZE = 16 };
#define EVP_MAX_IV_LENGTH	EVP_MAX_IV_LENGTH
enum { EVP_CTRL_GCM_SET_IV_FIXED = 1, EVP_CTRL_GCM_IV_GEN, EVP_CTRL_GCM_SET_TAG,
    EVP_CTRL_GCM_GET_TAG };

typedef struct { uint64_t room[64]; } AES_KEY;

int AES_set_encrypt_key(const unsigned char *key, int bits, AES_KEY *k);
void AES_encrypt(const unsigned char *in, unsigned char *out, const AES_KEY *k);
const EVP_CIPHER *EVP_aes_128_cbc(void);
const EVP_CIPHER *EVP_aes_192_cbc(void);
const EVP_CIPHER *EVP_aes_256_cbc(void);
const EVP_CIPHER *EVP_aes_128_ctr(void);
const EVP_CIPHER *EVP_aes_192_ctr(void);
const EVP_CIPHER *EVP_aes_256_ctr(void);
const EVP_CIPHER *EVP_aes_128_gcm(void);
const EVP_CIPHER *EVP_aes_256_gcm(void);
EVP_CIPHER_CTX *EVP_CIPHER_CTX_new(void);
void EVP_CIPHER_CTX_free(EVP_CIPHER_CTX *c);
int EVP_CipherInit(EVP_CIPHER_CTX *c, const EVP_CIPHER *t, const unsigned char *key,
    const unsigned char *iv, int seal);
/* At least 0 if it went well. For GCM, out is NULL for what's only checked, and in
 * as well at the end. */
int EVP_Cipher(EVP_CIPHER_CTX *c, unsigned char *out, const unsigned char *in,
    unsigned int n);
int EVP_CIPHER_CTX_ctrl(EVP_CIPHER_CTX *c, int what, int n, void *p);
int EVP_CIPHER_CTX_get_iv_length(const EVP_CIPHER_CTX *c);
int EVP_CIPHER_CTX_get_key_length(const EVP_CIPHER_CTX *c);
int EVP_CIPHER_CTX_set_key_length(EVP_CIPHER_CTX *c, int n);
int EVP_CIPHER_CTX_get_updated_iv(EVP_CIPHER_CTX *c, void *p, size_t n);
unsigned char *EVP_CIPHER_CTX_iv_noconst(EVP_CIPHER_CTX *c);
#define EVP_CIPHER_CTX_iv_length	EVP_CIPHER_CTX_get_iv_length
#define EVP_CIPHER_CTX_key_length	EVP_CIPHER_CTX_get_key_length

/* ---- Keys of any kind ---- */

enum { EVP_PKEY_NONE, EVP_PKEY_RSA = 6, EVP_PKEY_EC = 408, EVP_PKEY_HKDF = 1036,
    EVP_PKEY_ED25519 = 1087 };
#define EVP_PKEY_ED25519	EVP_PKEY_ED25519

EVP_PKEY *EVP_PKEY_new(void);
void EVP_PKEY_free(EVP_PKEY *k);
int EVP_PKEY_up_ref(EVP_PKEY *k);
int EVP_PKEY_get_base_id(const EVP_PKEY *k);
int EVP_PKEY_get_bits(const EVP_PKEY *k);
int EVP_PKEY_get_size(const EVP_PKEY *k);
int EVP_PKEY_cmp(const EVP_PKEY *a, const EVP_PKEY *b);
int EVP_PKEY_assign(EVP_PKEY *k, int type, void *key);
int EVP_PKEY_set1_RSA(EVP_PKEY *k, RSA *r);
int EVP_PKEY_set1_EC_KEY(EVP_PKEY *k, EC_KEY *e);
const RSA *EVP_PKEY_get0_RSA(const EVP_PKEY *k);
const EC_KEY *EVP_PKEY_get0_EC_KEY(const EVP_PKEY *k);
RSA *EVP_PKEY_get1_RSA(EVP_PKEY *k);
EC_KEY *EVP_PKEY_get1_EC_KEY(EVP_PKEY *k);
EVP_PKEY *EVP_PKEY_new_raw_private_key(int type, ENGINE *e, const unsigned char *p,
    size_t n);
EVP_PKEY *EVP_PKEY_new_raw_public_key(int type, ENGINE *e, const unsigned char *p,
    size_t n);
int EVP_PKEY_get_raw_private_key(const EVP_PKEY *k, unsigned char *p, size_t *n);
int EVP_PKEY_get_raw_public_key(const EVP_PKEY *k, unsigned char *p, size_t *n);
#define EVP_PKEY_base_id	EVP_PKEY_get_base_id
#define EVP_PKEY_id		EVP_PKEY_get_base_id
#define EVP_PKEY_bits		EVP_PKEY_get_bits
#define EVP_PKEY_size		EVP_PKEY_get_size
#define EVP_PKEY_assign_RSA(k, r)	EVP_PKEY_assign(k, EVP_PKEY_RSA, r)
#define EVP_PKEY_assign_EC_KEY(k, e)	EVP_PKEY_assign(k, EVP_PKEY_EC, e)

EVP_PKEY_CTX *EVP_PKEY_CTX_new(EVP_PKEY *k, ENGINE *e);
EVP_PKEY_CTX *EVP_PKEY_CTX_new_id(int type, ENGINE *e);
void EVP_PKEY_CTX_free(EVP_PKEY_CTX *c);
int EVP_PKEY_keygen_init(EVP_PKEY_CTX *c);
int EVP_PKEY_paramgen_init(EVP_PKEY_CTX *c);
int EVP_PKEY_keygen(EVP_PKEY_CTX *c, EVP_PKEY **k);
int EVP_PKEY_paramgen(EVP_PKEY_CTX *c, EVP_PKEY **k);
int EVP_PKEY_CTX_set_rsa_keygen_bits(EVP_PKEY_CTX *c, int bits);
int EVP_PKEY_CTX_set_ec_paramgen_curve_nid(EVP_PKEY_CTX *c, int nid);
int EVP_PKEY_CTX_set_rsa_padding(EVP_PKEY_CTX *c, int padding);
int EVP_PKEY_CTX_set_signature_md(EVP_PKEY_CTX *c, const EVP_MD *m);
int EVP_PKEY_CTX_set_hkdf_md(EVP_PKEY_CTX *c, const EVP_MD *m);
int EVP_PKEY_CTX_set1_hkdf_salt(EVP_PKEY_CTX *c, const unsigned char *p, int n);
int EVP_PKEY_CTX_set1_hkdf_key(EVP_PKEY_CTX *c, const unsigned char *p, int n);
int EVP_PKEY_CTX_add1_hkdf_info(EVP_PKEY_CTX *c, const unsigned char *p, int n);
int EVP_PKEY_derive_init(EVP_PKEY_CTX *c);
int EVP_PKEY_derive_set_peer(EVP_PKEY_CTX *c, EVP_PKEY *theirs);
int EVP_PKEY_derive(EVP_PKEY_CTX *c, unsigned char *out, size_t *n);
int EVP_PKEY_verify_init(EVP_PKEY_CTX *c);
int EVP_PKEY_verify(EVP_PKEY_CTX *c, const unsigned char *sig, size_t sig_n,
    const unsigned char *digest, size_t n);
int EVP_DigestSignInit(EVP_MD_CTX *c, EVP_PKEY_CTX **p, const EVP_MD *m, ENGINE *e,
    EVP_PKEY *k);
int EVP_DigestSign(EVP_MD_CTX *c, unsigned char *sig, size_t *sig_n,
    const unsigned char *p, size_t n);
int EVP_DigestVerifyInit(EVP_MD_CTX *c, EVP_PKEY_CTX **p, const EVP_MD *m, ENGINE *e,
    EVP_PKEY *k);
int EVP_DigestVerify(EVP_MD_CTX *c, const unsigned char *sig, size_t sig_n,
    const unsigned char *p, size_t n);

/* ---- Keys and certificates in files ---- */

#define BIO_CTRL_INFO		3
#define BIO_get_mem_data(b, p)	BIO_ctrl(b, BIO_CTRL_INFO, 0, (char *)(p))

const BIO_METHOD *BIO_s_mem(void);
BIO *BIO_new(const BIO_METHOD *m);
BIO *BIO_new_mem_buf(const void *p, int n);
int BIO_free(BIO *b);
int BIO_write(BIO *b, const void *p, int n);
long BIO_ctrl(BIO *b, int what, long n, void *p);

EVP_PKEY *PEM_read_bio_PrivateKey(BIO *b, EVP_PKEY **k, pem_password_cb *ask,
    void *also);
EVP_PKEY *PEM_read_PUBKEY(FILE *f, EVP_PKEY **k, pem_password_cb *ask, void *also);
RSA *PEM_read_RSAPublicKey(FILE *f, RSA **r, pem_password_cb *ask, void *also);
int PEM_write_bio_PrivateKey(BIO *b, const EVP_PKEY *k, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also);
int PEM_write_bio_RSAPrivateKey(BIO *b, const RSA *r, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also);
int PEM_write_bio_ECPrivateKey(BIO *b, const EC_KEY *k, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also);
int PEM_write_RSAPrivateKey(FILE *f, const RSA *r, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also);
int PEM_write_ECPrivateKey(FILE *f, const EC_KEY *k, const EVP_CIPHER *t,
    const unsigned char *word, int n, pem_password_cb *ask, void *also);
int PEM_write_RSAPublicKey(FILE *f, const RSA *r);
int PEM_write_RSA_PUBKEY(FILE *f, const RSA *r);
int PEM_write_EC_PUBKEY(FILE *f, const EC_KEY *k);

ASN1_OCTET_STRING *d2i_ASN1_OCTET_STRING(ASN1_OCTET_STRING **to,
    const unsigned char **p, long n);
void ASN1_OCTET_STRING_free(ASN1_OCTET_STRING *s);
const unsigned char *ASN1_STRING_get0_data(const ASN1_OCTET_STRING *s);
int ASN1_STRING_length(const ASN1_OCTET_STRING *s);
X509 *d2i_X509(X509 **to, const unsigned char **p, long n);
X509 *d2i_X509_bio(BIO *b, X509 **to);
void X509_free(X509 *x);
EVP_PKEY *X509_get_pubkey(X509 *x);
X509_NAME *d2i_X509_NAME(X509_NAME **to, const unsigned char **p, long n);
void X509_NAME_free(X509_NAME *n);
char *X509_NAME_oneline(const X509_NAME *n, char *buf, int size);

#endif
