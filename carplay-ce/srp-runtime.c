/* SPDX-License-Identifier: GPL-3.0-or-later
 * Namespaced freestanding memory helpers for the BearSSL integer subset. */
#include <stddef.h>
#include <stdint.h>
void*cp_srp_memcpy(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;while(n--)*a++=*b++;return d;}
void*cp_srp_memset(void*d,int value,size_t n){unsigned char*a=d;while(n--)*a++=(unsigned char)value;return d;}
void*cp_srp_memmove(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;if((uintptr_t)a>(uintptr_t)b&&(uintptr_t)a-(uintptr_t)b<n){while(n){n--;a[n]=b[n];}}else while(n--)*a++=*b++;return d;}
