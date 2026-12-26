#include <openssl/evp.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
unsigned char H[80];volatile int done;int nt;
void*w(void*a){unsigned n=(size_t)a;unsigned char h[80],o[32];memcpy(h,H,80);
 for(;!done;n+=nt){memcpy(h+76,&n,4);EVP_PBE_scrypt((char*)h,80,h,80,1024,1,1,1<<21,o,32);
 if(!o[31]&&!o[30]&&o[29]<0x10&&!(o[29]==0x0f&&o[28]==0xff)){done=1;printf("%u\n",n);fflush(stdout);_exit(0);}}return 0;}
int main(int c,char**v){nt=atoi(v[2]);for(int i=0;i<80;i++)sscanf(v[1]+2*i,"%2hhx",H+i);pthread_t t[64];
 for(size_t i=0;i<nt;i++)pthread_create(t+i,0,w,(void*)i);pthread_join(t[0],0);}
