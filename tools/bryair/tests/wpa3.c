/* SPDX-License-Identifier: 0BSD */
/* See wpa3.py. */
#include "includes.h"
#include "common.h"
#include "crypto.h"
#include "common/ieee802_11_defs.h"
#include "common/sae.h"
#include "wpabuf.h"
int common_module_tests(void);
static int pair(int group, int h2e) {
	struct sae_data a, b; u8 x[6]={1,2,3,4,5,6}, y[6]={6,5,4,3,2,1}; int r=-1;
	struct wpabuf *ca=wpabuf_alloc(2000),*cb=wpabuf_alloc(2000),*fa=wpabuf_alloc(500),*fb=wpabuf_alloc(500);
	const u8 *t; size_t tl; int g[2]={group,0}; int ie=0;
	memset(&a,0,sizeof a); memset(&b,0,sizeof b);
	if (sae_set_group(&a,group)||sae_set_group(&b,group)) return -2;
	if (h2e) { struct sae_pt *p=sae_derive_pt(g,(const u8*)"net",3,(const u8*)"secret12",8,NULL,0);
		if(!p) return -3;
		if (sae_prepare_commit_pt(&a,p,x,y,NULL,NULL)||sae_prepare_commit_pt(&b,p,y,x,NULL,NULL)) return -4; sae_deinit_pt(p);
	} else if (sae_prepare_commit(x,y,(const u8*)"secret12",8,&a)||sae_prepare_commit(y,x,(const u8*)"secret12",8,&b)) return -5;
	if (sae_write_commit(&a,ca,NULL,NULL,0)||sae_write_commit(&b,cb,NULL,NULL,0)) return -6;
	if (sae_parse_commit(&a,wpabuf_head(cb),wpabuf_len(cb),&t,&tl,g,h2e,&ie)) return -7;
	if (sae_parse_commit(&b,wpabuf_head(ca),wpabuf_len(ca),&t,&tl,g,h2e,&ie)) return -8;
	if (sae_process_commit(&a)||sae_process_commit(&b)) return -9;
	if (sae_write_confirm(&a,fa)||sae_write_confirm(&b,fb)) return -10;
	if (sae_check_confirm(&a,wpabuf_head(fb),wpabuf_len(fb),&ie)||sae_check_confirm(&b,wpabuf_head(fa),wpabuf_len(fa),&ie)) return -11;
	r = memcmp(a.pmk,b.pmk,32)?-12:0;
	((u8*)wpabuf_mhead(fb))[9]^=1; if (!sae_check_confirm(&a,wpabuf_head(fb),wpabuf_len(fb),&ie)) return -13;
	return r;
}
static struct crypto_bignum *hx(const char *s){u8 b[1100];size_t n=strlen(s)/2;hexstr2bin(s,b,n);return crypto_bignum_init_set(b,n);}
static void out(struct crypto_bignum *a){u8 b[1100];int n=crypto_bignum_to_bin(a,b,sizeof b,0);for(int i=0;i<n;i++)printf("%02x",b[i]);}
int main(int c,char**v){
	if(c==1){ wpa_debug_level=MSG_ERROR; printf("vectors: %d\n",common_module_tests());
	int gs[]={19,20,21,15,16,17,18}; for(int i=0;i<7;i++)for(int h=0;h<2;h++)printf("group %d%s: %d\n",gs[i],h?" h2e":"",pair(gs[i],h));return 0;}
	char a[4096],b[4096],m[4096]; while(scanf("%4095s %4095s %4095s",a,b,m)==3){
		struct crypto_bignum *A=hx(a),*B=hx(b),*M=hx(m),*r=crypto_bignum_init();
#define R(x) if((x)<0)printf("no");else out(r);putchar(' ');
		R(crypto_bignum_add(A,B,r)) R(crypto_bignum_sub(A,B,r)) R(crypto_bignum_mod(A,M,r)) R(crypto_bignum_div(A,B,r)) R(crypto_bignum_addmod(A,B,M,r)) R(crypto_bignum_mulmod(A,B,M,r)) R(crypto_bignum_exptmod(A,B,M,r)) R(crypto_bignum_inverse(A,M,r)) R(crypto_bignum_rshift(A,67,r))
		printf("%d %d\n",crypto_bignum_legendre(A,M),crypto_bignum_cmp(A,B)); }
}
