// Lit un capteur du SLPI (Qualcomm) directement par QRTR, sans libssc : fréquence choisie, heure du capteur.
// slpi-capteur HZ SECONDES [gyro|accel|ois_manager] [attr]   (OIS="xgain,ygain,xdelay,ydelay,xoff,yoff,mode" : démarre l'OIS)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <poll.h>
#include <time.h>
#include <errno.h>
#include <sys/socket.h>
#include <linux/qrtr.h>
#ifndef AF_QIPCRTR
#define AF_QIPCRTR 42
#endif
static uint64_t ticks(void){uint64_t v;asm volatile("isb; mrs %0, cntvct_el0":"=r"(v));return v;}
static void horloge(void){struct timespec a;uint64_t t0=ticks();clock_gettime(CLOCK_MONOTONIC,&a);uint64_t t1=ticks();fprintf(stderr,"horloge %lu %lu\n",(t0+t1)/2,a.tv_sec*1000000000ull+a.tv_nsec);}
static uint8_t *pv(uint8_t*p,uint64_t v){while(v>127){*p++=v|128;v>>=7;}*p++=v;return p;}
static uint8_t *f64(uint8_t*p,int f,uint64_t v){*p++=f<<3|1;memcpy(p,&v,8);return p+8;}
static uint8_t *f32(uint8_t*p,int f,uint32_t v){*p++=f<<3|5;memcpy(p,&v,4);return p+4;}
static uint8_t *vi(uint8_t*p,int f,uint64_t v){*p++=f<<3;return pv(p,v);}
static uint8_t *by(uint8_t*p,int f,const void*d,size_t n){*p++=f<<3|2;p=pv(p,n);memcpy(p,d,n);return p+n;}
struct champ{int f,w;uint64_t v;const uint8_t*d;size_t n;};
static const uint8_t *lit(const uint8_t*p,const uint8_t*e,struct champ*c){
	uint64_t v=0;int s=0;if(p>=e)return NULL;
	do{if(p>=e)return NULL;v|=(uint64_t)(*p&127)<<s;s+=7;}while(*p++&128);
	c->f=v>>3;c->w=v&7;c->v=0;c->d=NULL;c->n=0;
	switch(c->w){
	case 0:s=0;do{if(p>=e)return NULL;c->v|=(uint64_t)(*p&127)<<s;s+=7;}while(*p++&128);return p;
	case 1:if(e-p<8)return NULL;memcpy(&c->v,p,8);return p+8;
	case 5:if(e-p<4)return NULL;memcpy(&c->v,p,4);return p+4;
	case 2:v=0;s=0;do{if(p>=e)return NULL;v|=(uint64_t)(*p&127)<<s;s+=7;}while(*p++&128);
		if((uint64_t)(e-p)<v)return NULL;c->d=p;c->n=v;return p+v;}
	return NULL;}
static int fd;static struct sockaddr_qrtr sv;static uint16_t txn;
static void envoie(uint64_t lo,uint64_t hi,uint32_t id,const uint8_t*m,size_t n){
	uint8_t u[32],c[8],b[512],r[1024],q[1100],*p;
	p=f64(u,1,lo);p=f64(p,2,hi);size_t nu=p-u;
	p=vi(c,1,1);p=vi(p,2,0);size_t nc=p-c;
	p=b;if(m)p=by(p,2,m,n);size_t nb=p-b;
	p=by(r,1,u,nu);p=f32(p,2,id);p=by(p,3,c,nc);p=by(p,4,b,nb);size_t nr=p-r;
	uint16_t t=++txn,mid=0x20,len=3+2+nr+4,l1=2+nr,l2=nr,un=1;
	p=q;*p++=0;memcpy(p,&t,2);p+=2;memcpy(p,&mid,2);p+=2;memcpy(p,&len,2);p+=2;
	*p++=1;memcpy(p,&l1,2);p+=2;memcpy(p,&l2,2);p+=2;memcpy(p,r,nr);p+=nr;
	*p++=0x10;memcpy(p,&un,2);p+=2;*p++=1;
	if(sendto(fd,q,p-q,0,(void*)&sv,sizeof sv)<0)perror("sendto");}
int main(int c,char**v){
	float hz=c>1?atof(v[1]):200;double dur=c>2?atof(v[2]):5;const char*type=c>3?v[3]:"gyro";
	int cherche_attr=c>4;
	fd=socket(AF_QIPCRTR,SOCK_DGRAM,0);if(fd<0){perror("socket");return 1;}
	struct sockaddr_qrtr me;socklen_t sl=sizeof me;getsockname(fd,(void*)&me,&sl);
	struct qrtr_ctrl_pkt k={0};k.cmd=QRTR_TYPE_NEW_LOOKUP;k.server.service=400;
	struct sockaddr_qrtr ct=me;ct.sq_port=QRTR_PORT_CTRL;
	if(sendto(fd,&k,sizeof k,0,(void*)&ct,sizeof ct)<0){perror("lookup");return 1;}
	horloge();
	uint64_t lo=0,hi=0;int etat=0;uint64_t fin=ticks()+19200000ull*(uint64_t)(dur*1000+1500)/1000;
	static uint8_t b[65536];
	while(ticks()<fin){
		struct pollfd pf={fd,POLLIN,0};if(poll(&pf,1,200)<=0)continue;
		struct sockaddr_qrtr de;sl=sizeof de;ssize_t n=recvfrom(fd,b,sizeof b,0,(void*)&de,&sl);uint64_t tr=ticks();
		if(n<=0)continue;
		if(de.sq_port==QRTR_PORT_CTRL){
			struct qrtr_ctrl_pkt*q=(void*)b;
			if(q->cmd==QRTR_TYPE_NEW_SERVER&&q->server.service==400&&!etat){
				sv.sq_family=AF_QIPCRTR;sv.sq_node=q->server.node;sv.sq_port=q->server.port;etat=1;
				fprintf(stderr,"service 400 : noeud %u port %u instance %x\n",sv.sq_node,sv.sq_port,q->server.instance);
				uint8_t m[64],*p=by(m,1,type,strlen(type));
				envoie(0xABABABABABABABABull,0xABABABABABABABABull,512,m,p-m);
			}
			continue;}
		if(n<7)continue;uint16_t mid;memcpy(&mid,b+3,2);
		if(getenv("BRUT")){fprintf(stderr,"recu %zd :",n);for(int i=0;i<n&&i<120;i++)fprintf(stderr," %02x",b[i]);fprintf(stderr,"\n");}
		if(b[0]!=4)continue;
		const uint8_t*p=b+7,*e=b+n;
		while(p+3<=e){uint8_t t=*p;uint16_t l;memcpy(&l,p+1,2);p+=3;if(p+l>e)break;
			if(t==2&&l>2){const uint8_t*r=p+2,*re=p+l;struct champ f;uint64_t ulo=0,uhi=0;
				while((r=lit(r,re,&f))){
					if(f.f==1){struct champ g;const uint8_t*x=f.d,*xe=f.d+f.n;while((x=lit(x,xe,&g))){if(g.f==1)ulo=g.v;if(g.f==2)uhi=g.v;}}
					if(f.f==2){struct champ g,m={0};uint32_t id=0;uint64_t ts=0;const uint8_t*x=f.d,*xe=f.d+f.n;
						while((x=lit(x,xe,&g))){if(g.f==1)id=g.v;if(g.f==2)ts=g.v;if(g.f==3)m=g;}
						if(id==768&&ulo==0xABABABABABABABABull){
							x=m.d;xe=x+m.n;int nb=0;
							while(x&&(x=lit(x,xe,&g)))if(g.f==2){struct champ h;const uint8_t*y=g.d,*ye=y+g.n;uint64_t a=0,z=0;
								while((y=lit(y,ye,&h))){if(h.f==1)a=h.v;if(h.f==2)z=h.v;}
								fprintf(stderr,"%s : %016lx%016lx\n",type,z,a);if(!nb++){lo=a;hi=z;}}
							if(nb&&etat==1){etat=2;if(cherche_attr){uint8_t q[4],*w=vi(q,1,0);envoie(lo,hi,1,q,w-q);}
								char*o=getenv("OIS");if(o){uint8_t q[128],*w=q;for(int i=1;i<=7&&o;i++){long z=strtol(o,&o,10);if(*o==',')o++;w=vi(w,i,(uint64_t)z);}
									envoie(lo,hi,525,q,w-q);horloge();}
								else{uint8_t q[8],*w;uint32_t hb;memcpy(&hb,&hz,4);w=f32(q,1,hb);envoie(lo,hi,513,q,w-q);}}
						}else if(id==1025){float a[8]={0};int na=0;x=m.d;xe=x+m.n;
							while(x&&(x=lit(x,xe,&g))){if(g.f==1&&g.w==5&&na<8){uint32_t q=g.v;memcpy(&a[na++],&q,4);}
								if(g.f==1&&g.w==2)for(size_t i=0;i+4<=g.n&&na<8;i+=4)memcpy(&a[na++],g.d+i,4);}
							printf("%lu %lu %.6f %.6f %.6f\n",ts,tr,a[0],a[1],a[2]);
						}else if(id==1024){float a[64];int na=0;x=m.d;xe=x+m.n;
							while(x&&(x=lit(x,xe,&g)))if(g.f==1){if(g.w==5&&na<64){uint32_t q=g.v;memcpy(&a[na++],&q,4);}if(g.w==2)for(size_t i=0;i+4<=g.n&&na<64;i+=4)memcpy(&a[na++],g.d+i,4);}
							printf("%lu %lu",ts,tr);for(int i=0;i<na;i++)printf(" %.3f",a[i]);printf("\n");
						}else if(id==128){fprintf(stderr,"attributs :");
							x=m.d;xe=x+m.n;while(x&&(x=lit(x,xe,&g)))if(g.f==1){struct champ h;const uint8_t*y=g.d,*ye=y+g.n;
								while((y=lit(y,ye,&h))){if(h.f==1)fprintf(stderr,"\n  %lu :",h.v);
									if(h.f==2){struct champ i;const uint8_t*s=h.d,*se=s+h.n;while((s=lit(s,se,&i))){struct champ j;const uint8_t*o=i.d,*oe=o+i.n;
										while(o&&(o=lit(o,oe,&j))){if(j.f==2)fprintf(stderr," \"%.*s\"",(int)j.n,j.d);if(j.f==3){float q;uint32_t w=j.v;memcpy(&q,&w,4);fprintf(stderr," %g",q);}
											if(j.f==4)fprintf(stderr," %lu",j.v);if(j.f==5)fprintf(stderr," b%lu",j.v);
											if(j.f==1)fprintf(stderr," [%zu]",j.n);}}}}}
							fprintf(stderr,"\n");
						}else{fprintf(stderr,"message %u, %zu octets :",id,m.n);for(size_t i=0;i<m.n&&i<48;i++)fprintf(stderr," %02x",m.d[i]);fprintf(stderr,"\n");}
					}}}
			p+=l;}
	}
	horloge();if(etat==2)envoie(lo,hi,10,NULL,0);
	return 0;}
