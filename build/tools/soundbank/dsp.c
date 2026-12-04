// Minimal Nintendo DSP-ADPCM (GC/3DS) mono decoder + encoder
// usage: dsp dec <in.adpcm> <coefs.bin(32B BE)> <nsamples> <out.pcm>     (s16le)
//        dsp enc <in.pcm s16le> <out.adpcm> <out_coefs.bin> <out_ps.bin>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
static int clamp16(int v){return v<-32768?-32768:v>32767?32767:v;}
static unsigned char* rd(const char*p,long*n){FILE*f=fopen(p,"rb");if(!f){perror(p);exit(1);}fseek(f,0,2);*n=ftell(f);fseek(f,0,0);unsigned char*b=malloc(*n+16);fread(b,1,*n,f);fclose(f);return b;}
static void wr(const char*p,const void*b,long n){FILE*f=fopen(p,"wb");fwrite(b,1,n,f);fclose(f);}
static void decode(const unsigned char*a,const int16_t*c,long ns,int16_t*out){
  int h1=0,h2=0; long i=0;
  for(long fr=0;i<ns;fr++){ const unsigned char*p=a+fr*8; int ps=p[0]; int sc=1<<(ps&15); int ci=(ps>>4)&7; int c1=c[ci*2],c2=c[ci*2+1];
    for(int k=0;k<14&&i<ns;k++){ int nib=(p[1+k/2]>>((k&1)?0:4))&15; if(nib>=8)nib-=16;
      int s=clamp16((((nib*sc)<<11)+1024+c1*h1+c2*h2)>>11); out[i++]=s; h2=h1;h1=s; } }
}
// --- coefficient design: Lloyd iterations on per-frame 2-tap least squares ---
typedef struct{double r11,r12,r22,r01,r02,r00;}Acc;
static void acc_frame(const int16_t*x,long ns,long fr,Acc*a){ memset(a,0,sizeof*a);
  for(int k=0;k<14;k++){ long n=fr*14+k; if(n>=ns)break; double x0=x[n],x1=n>0?x[n-1]:0,x2=n>1?x[n-2]:0;
    a->r11+=x1*x1;a->r12+=x1*x2;a->r22+=x2*x2;a->r01+=x0*x1;a->r02+=x0*x2;a->r00+=x0*x0;} }
static double cost(const Acc*a,double c1,double c2){ return a->r00-2*c1*a->r01-2*c2*a->r02+c1*c1*a->r11+2*c1*c2*a->r12+c2*c2*a->r22; }
static void solve(const Acc*a,double*c1,double*c2){ double det=a->r11*a->r22-a->r12*a->r12;
  if(fabs(det)<1e-6){ *c1=a->r11>1e-6?a->r01/a->r11:0; *c2=0; } else { *c1=(a->r01*a->r22-a->r02*a->r12)/det; *c2=(a->r02*a->r11-a->r01*a->r12)/det; }
  // keep stable & in s16 range (coef/2048)
  if(*c1>7.99)*c1=7.99; if(*c1<-8)*c1=-8; if(*c2>7.99)*c2=7.99; if(*c2<-8)*c2=-8;
  // stability triangle for 2-pole predictor: |c2|<1, |c1|<1-c2
  if(*c2>0.998)*c2=0.998; if(*c2<-0.998)*c2=-0.998; double lim=1.0-*c2-1e-3; if(*c1>lim)*c1=lim; if(*c1<-lim)*c1=-lim; }
static void design(const int16_t*x,long ns,int16_t*coef){
  long nf=(ns+13)/14; Acc*A=malloc(sizeof(Acc)*nf); for(long f=0;f<nf;f++)acc_frame(x,ns,f,&A[f]);
  double C[8][2]={{0,0},{1,0},{2,-1},{0.5,0},{1.5,-0.6},{1.8,-0.85},{0.9,-0.4},{1.2,-0.2}};
  int*as=malloc(sizeof(int)*nf);
  for(int it=0;it<12;it++){
    for(long f=0;f<nf;f++){int b=0;double bc=1e300;for(int k=0;k<8;k++){double v=cost(&A[f],C[k][0],C[k][1]);if(v<bc){bc=v;b=k;}}as[f]=b;}
    for(int k=0;k<8;k++){Acc s;memset(&s,0,sizeof s);long cnt=0;for(long f=0;f<nf;f++)if(as[f]==k){s.r11+=A[f].r11;s.r12+=A[f].r12;s.r22+=A[f].r22;s.r01+=A[f].r01;s.r02+=A[f].r02;s.r00+=A[f].r00;cnt++;}
      if(cnt&&k!=0){double c1,c2;solve(&s,&c1,&c2);C[k][0]=c1;C[k][1]=c2;} }
  }
  for(int k=0;k<8;k++){coef[k*2]=(int16_t)lrint(C[k][0]*2048);coef[k*2+1]=(int16_t)lrint(C[k][1]*2048);}
  free(A);free(as);
}
static long encode(const int16_t*x,long ns,const int16_t*c,unsigned char*out){
  int h1=0,h2=0; long nf=(ns+13)/14;
  for(long f=0;f<nf;f++){ double best=1e300; unsigned char bf[8]; int bh1=0,bh2=0;
    for(int ci=0;ci<8;ci++) for(int sc=0;sc<12;sc++){
      int a1=h1,a2=h2; double err=0; unsigned char fb[8]; memset(fb,0,8); fb[0]=(ci<<4)|sc; int c1=c[ci*2],c2=c[ci*2+1];
      for(int k=0;k<14;k++){ long n=f*14+k; int tgt=n<ns?x[n]:0; int pred=c1*a1+c2*a2+1024; 
        double q=((double)((tgt<<11)-pred))/(double)(1<<(11+sc)); int nib=(int)lrint(q); if(nib>7)nib=7; if(nib<-8)nib=-8;
        int s=clamp16((((nib<<sc)<<11)+pred)>>11);
        // try neighbour nibble if better
        int nb2=nib+(q>nib?1:-1); if(nb2>=-8&&nb2<=7){int s2=clamp16((((nb2<<sc)<<11)+pred)>>11); if(abs(s2-tgt)<abs(s-tgt)){nib=nb2;s=s2;}}
        double e=s-tgt; err+=e*e; if(err>=best)break;
        fb[1+k/2]|=(nib&15)<<((k&1)?0:4); a2=a1;a1=s; }
      if(err<best){best=err;memcpy(bf,fb,8);bh1=a1;bh2=a2;}
    }
    memcpy(out+f*8,bf,8); h1=bh1;h2=bh2; }
  return nf*8;
}
int main(int argc,char**argv){
  if(argc>1&&!strcmp(argv[1],"dec")){ long na,nc; unsigned char*a=rd(argv[2],&na),*cb=rd(argv[3],&nc); long ns=atol(argv[4]);
    int16_t c[16]; for(int i=0;i<16;i++)c[i]=(int16_t)((cb[i*2]<<8)|cb[i*2+1]); int16_t*o=malloc(ns*2); decode(a,c,ns,o); wr(argv[5],o,ns*2); return 0; }
  if(argc>1&&!strcmp(argv[1],"enc")){ long n; unsigned char*b=rd(argv[2],&n); long ns=n/2; int16_t*x=(int16_t*)b; int16_t c[16]; design(x,ns,c);
    unsigned char*o=calloc((ns+13)/14*8+8,1); long on=encode(x,ns,c,o); wr(argv[3],o,on);
    unsigned char cb[32]; for(int i=0;i<16;i++){cb[i*2]=(c[i]>>8)&255;cb[i*2+1]=c[i]&255;} wr(argv[4],cb,32); unsigned char ps=o[0]; wr(argv[5],&ps,1); return 0; }
  fprintf(stderr,"usage\n"); return 1; }
