/* A small model of the Spectrum Next, enough to run the prototype without an emulator:
   Z80 (documented instructions, T-states), NEXTREG/MUL D,E, the MMU, Layer 2 320x256 with scroll, the raster line.
   It is NOT a cycle-exact Next. Unknown opcodes stop it. Counts memory reads so a wait state per read can be added.
   usage: nextmodel GAME.NEX main.map script...    script words:
     run N            N frames      key X / nokey   hold a letter (QAOP or 1-8)
     shot FILE.ppm    the screen    call LABEL      run a routine, print its cost
     time A B         print the cost of the next A..B passage while running frames */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16;
static u8 pg[224][8192], rom[8192], mmu[8], nr[256];
static u8 A,F,B,C,D,E,H,L,IXH,IXL,IYH,IYL; static int idx; static u16 pc, sp; static u16 BC2,DE2,HL2,AF2;
static unsigned long long T, rd; static int iff;
static u8 sel, pal[512], clip[4], l2on; static int pali, clipi, palhalf; static char keyheld;
enum { CF=1,NF=2,PF=4,HF=16,ZF=64,SF=128 };
static u8 *at(u16 a) { u8 m = mmu[a>>13]; return (m==255 ? rom : pg[m]) + (a & 8191); }
static u8 r8(u16 a) { rd++; return *at(a); }
static void w8(u16 a, u8 v) { if (mmu[a>>13]!=255) *at(a)=v; }
static u16 r16(u16 a) { return r8(a) | r8(a+1)<<8; }
static void w16(u16 a, u16 v) { w8(a,(u8)v); w8(a+1,v>>8); }
static u8 f8(void) { return r8(pc++); } static u16 f16(void) { u16 v=r16(pc); pc+=2; return v; }
static void die(const char *s, int op) { fprintf(stderr,"%s %02x at %04x\n",s,op,pc); exit(1); }
static u16 gBC(void){return B<<8|C;} static u16 gDE(void){return D<<8|E;} static u16 gHL(void){return H<<8|L;}
static void sBC(u16 v){B=v>>8;C=(u8)v;} static void sDE(u16 v){D=v>>8;E=(u8)v;} static void sHL(u16 v){H=v>>8;L=(u8)v;}
static void nextreg(u8 r, u8 v) {
    nr[r]=v;
    if (r>=0x50 && r<0x58) mmu[r-0x50]=v;
    else if (r==0x1C) { if (v&1) clipi=0; }
    else if (r==0x18) clip[clipi++&3]=v;
    else if (r==0x40) { pali=v; palhalf=0; }
    else if (r==0x44) { pal[(pali&255)*2+palhalf]=v; if ((palhalf^=1)==0) pali++; }
}
#define LINE (28000000/50/312)
static u8 in(u16 p) {
    if (p==0x253B) { int l=(int)(T/LINE%312); return sel==0x1F?l&255:sel==0x1E?l>>8:nr[sel]; }
    if ((p&255)==0xFE) {
        static const char *rows[8]={"^ZXCV","ASDFG","QWERT","12345","09876","POIUY","\nLKJH"," $MNB"};
        u8 v=0xFF; for (int r=0;r<8;r++) if (!(p>>8 & 1<<r)) for (int b=0;b<5;b++) if (keyheld && rows[r][b]==keyheld) v&=~(1<<b);
        return v;
    }
    return 0xFF;
}
static void out(u16 p, u8 v) { if (p==0x243B) sel=v; else if (p==0x253B) nextreg(sel,v); else if (p==0x123B) l2on=v>>1&1; }
static int par(u8 v){ v^=v>>4; v^=v>>2; v^=v>>1; return v&1?0:PF; }
static u8 sz(u8 v){ return (v&SF)|(v?0:ZF); }
static u8 get(int r,int ix){ switch(r){case 0:return B;case 1:return C;case 2:return D;case 3:return E;case 4:return ix?IXH:H;case 5:return ix?IXL:L;case 6:T+=3;return r8(gHL());default:return A;} }
static void put(int r,u8 v,int ix){ switch(r){case 0:B=v;break;case 1:C=v;break;case 2:D=v;break;case 3:E=v;break;case 4:if(ix)IXH=v;else H=v;break;case 5:if(ix)IXL=v;else L=v;break;case 6:T+=3;w8(gHL(),v);break;default:A=v;} }
static int cond(int c){ switch(c){case 0:return !(F&ZF);case 1:return F&ZF;case 2:return !(F&CF);case 3:return F&CF;case 4:return !(F&PF);case 5:return F&PF;case 6:return !(F&SF);default:return F&SF;} }
static void alu(int o,u8 v){
    int r; u8 c=F&CF;
    switch(o){
    case 0: case 1: r=A+v+(o?c:0); F=sz((u8)r)|(r>>8&1)|((A^v^r)&HF)|((~(A^v)&(A^r)&0x80)>>5); A=(u8)r; break;
    case 2: case 3: case 7: r=A-v-(o==3?c:0); F=sz((u8)r)|(r>>8&1)|((A^v^r)&HF)|(((A^v)&(A^r)&0x80)>>5)|NF; if(o!=7)A=(u8)r; break;
    case 4: A&=v; F=sz(A)|HF|par(A); break;
    case 5: A^=v; F=sz(A)|par(A); break;
    case 6: A|=v; F=sz(A)|par(A); break; }
}
static void addhl(u16 v,int ix){ u16 h=ix?(IXH<<8|IXL):gHL(); unsigned r=h+v; F=(F&(SF|ZF|PF))|(r>>16&1)|(((h^v^r)>>8)&HF); if(ix){IXH=(u8)(r>>8);IXL=(u8)r;}else sHL((u16)r); }
static u16 rp(int p){ return p==0?gBC():p==1?gDE():p==2?gHL():sp; }
static void srp(int p,u16 v){ if(p==0)sBC(v);else if(p==1)sDE(v);else if(p==2)sHL(v);else sp=v; }
static void push(u16 v){ sp-=2; w16(sp,v); } static u16 pop(void){ u16 v=r16(sp); sp+=2; return v; }
static void cb(void){
    u8 o=f8(); int r=o&7,y=o>>3&7; T+=8; u8 v=get(r,0); if(r==6&&o>>6!=1)T+=1;
    switch(o>>6){
    case 1: F=(F&CF)|HF|((v>>y&1)?0:ZF|PF); return;
    case 2: put(r,v&~(1<<y),0); return; case 3: put(r,v|1<<y,0); return; }
    u8 c=F&CF,n; switch(y){case 0:n=v<<1|v>>7;c=v>>7;break;case 1:n=v>>1|v<<7;c=v&1;break;case 2:n=v<<1|c;c=v>>7;break;case 3:n=v>>1|c<<7;c=v&1;break;
    case 4:n=v<<1;c=v>>7;break;case 5:n=(v>>1)|(v&128);c=v&1;break;case 7:n=v>>1;c=v&1;break;default:die("cb",o);return;}
    F=sz(n)|par(n)|c; put(r,n,0);
}
static void ed(void){
    u8 o=f8();
    if(o==0x91){u8 r=f8();nextreg(r,f8());T+=20;return;} if(o==0x92){nextreg(f8(),A);T+=17;return;}
    if(o==0x30){u16 v=D*E;sDE(v);T+=8;return;}
    if((o&0xC7)==0x40){u8 v=in(gBC());int r=o>>3&7;if(r!=6)put(r,v,0);F=(F&CF)|sz(v)|par(v);T+=12;return;}
    if((o&0xC7)==0x41){int r=o>>3&7;out(gBC(),r==6?0:get(r,0));T+=12;return;}
    if((o&0xC7)==0x43){u16 a=f16();if(o&8)srp(o>>4&3,r16(a));else w16(a,rp(o>>4&3));T+=20;return;}
    if((o&0xC7)==0x42){u16 h=gHL(),v=rp(o>>4&3);int c=F&CF;unsigned r=o&8?h+v+c:h-v-c;u16 q=(u16)r;F=(q>>8&SF)|(q?0:ZF)|(r>>16&1)|(o&8?0:NF);sHL(q);T+=15;return;}
    if(o==0xA0||o==0xB0){w8(gDE(),r8(gHL()));sHL(gHL()+1);sDE(gDE()+1);sBC(gBC()-1);F=(F&(SF|ZF|CF))|(gBC()?PF:0);T+=16;if(o==0xB0&&gBC()){pc-=2;T+=5;}return;}
    if(o==0x44){u8 v=A;A=0;alu(2,v);T+=8;return;}
    die("ed",o);
}
static u16 gix(void){return IXH<<8|IXL;} static void six(u16 v){IXH=v>>8;IXL=(u8)v;}
static void idxop(u8 o){
    int y=o>>3&7,z=o&7;
    if(o==0xE1){six(pop());T+=10;return;} if(o==0xE5){push(gix());T+=11;return;} if(o==0x21){six(f16());T+=10;return;}
    if(o==0x2A){six(r16(f16()));T+=16;return;} if(o==0x22){w16(f16(),gix());T+=16;return;}
    if(o==0x23){six(gix()+1);T+=6;return;} if(o==0x2B){six(gix()-1);T+=6;return;}
    if((o&0xCF)==0x09){int p=o>>4&3;addhl(p==2?gix():rp(p),1);T+=11;return;}
    if(o==0x36){u16 a=gix()+(int8_t)f8();w8(a,f8());T+=15;return;}
    if(o==0x34||o==0x35){u16 a=gix()+(int8_t)f8();u8 v=r8(a),n=o&1?v-1:v+1;F=(F&CF)|sz(n);w8(a,n);T+=19;return;}
    if(o>=0x40&&o<0x80&&z==6&&y!=6){u16 a=gix()+(int8_t)f8();put(y,r8(a),0);T+=15;return;}
    if(o>=0x70&&o<0x78&&z!=6){u16 a=gix()+(int8_t)f8();w8(a,get(z,0));T+=15;return;}
    if((o&0xC7)==0x86){u16 a=gix()+(int8_t)f8();alu(y,r8(a));T+=15;return;}
    if(o>=0x40&&o<0x80&&z!=6&&y!=6){T+=4;put(y,get(z,1),1);return;}
    if(o>=0x80&&o<0xC0&&z!=6){T+=4;alu(y,get(z,1));return;}
    if(o==0x26||o==0x2E){put(y,f8(),1);T+=7;return;}
    if(o==0x24||o==0x25||o==0x2C||o==0x2D){u8 v=get(y,1),n=o&1?v-1:v+1;F=(F&CF)|sz(n);put(y,n,1);T+=4;return;}
    die("index",o);
}
static void step(void){
    u8 o=f8(); int ix=0; idx=0;
    if(o==0xDD||o==0xFD){
        if(o==0xFD){u8 t=IXH;IXH=IYH;IYH=t;t=IXL;IXL=IYL;IYL=t;}
        T+=4; u8 q=f8(); idxop(q);
        if(o==0xFD){u8 t=IXH;IXH=IYH;IYH=t;t=IXL;IXL=IYL;IYL=t;}
        return; }
    if(o==0x76)die("halt",o);
    if(o>=0x40&&o<0x80){T+=4;put(o>>3&7,get(o&7,ix),ix);return;}
    if(o>=0x80&&o<0xC0){T+=4;alu(o>>3&7,get(o&7,ix));return;}
    if(o<0x40){int p=o>>4,y=o>>3&7;
        switch(o&7){
        case 0: switch(y){case 0:T+=4;return;case 1:{u16 t=A<<8|F;A=AF2>>8;F=(u8)AF2;AF2=t;T+=4;return;}
            case 2:{int8_t d=f8();T+=8;if(--B){pc+=d;T+=5;}return;} case 3:{int8_t d=f8();pc+=d;T+=12;return;}
            default:{int8_t d=f8();T+=7;if(cond(y-4)){pc+=d;T+=5;}return;}}
        case 1: if(o&8){addhl(rp(p),0);T+=11;}else{srp(p,f16());T+=10;}return;
        case 2: switch(y){case 0:w8(gBC(),A);T+=7;return;case 1:A=r8(gBC());T+=7;return;case 2:w8(gDE(),A);T+=7;return;case 3:A=r8(gDE());T+=7;return;
            case 4:w16(f16(),gHL());T+=16;return;case 5:sHL(r16(f16()));T+=16;return;case 6:w8(f16(),A);T+=13;return;default:A=r8(f16());T+=13;return;}
        case 3: srp(p,rp(p)+(o&8?-1:1));T+=6;return;
        case 4: case 5:{u8 v=get(y,ix),n=(o&1)?v-1:v+1;F=(F&CF)|sz(n)|((o&1)?NF|(v==0x80?PF:0):(v==0x7F?PF:0));put(y,n,ix);T+=4;if(y==6)T+=1;return;}
        case 6: put(y,f8(),ix);T+=7;return;
        case 7: {u8 c=F&CF; switch(y){case 0:c=A>>7;A=A<<1|c;break;case 1:c=A&1;A=A>>1|c<<7;break;case 2:{u8 n=A>>7;A=A<<1|c;c=n;break;}case 3:{u8 n=A&1;A=A>>1|c<<7;c=n;break;}
            case 5:A=~A;F|=HF|NF;T+=4;return;case 6:F|=CF;T+=4;return;case 7:F^=CF;T+=4;return;default:die("op",o);}
            F=(F&(SF|ZF|PF))|c;T+=4;return;}}}
    int y=o>>3&7;
    switch(o&7){
    case 0:T+=5;if(cond(y)){pc=pop();T+=6;}return;
    case 1:if(!(o&8)){u16 v=pop();T+=10;if((o>>4&3)==3){A=v>>8;F=(u8)v;}else srp(o>>4&3,v);return;}
        if(o==0xC9){pc=pop();T+=10;return;} if(o==0xE9){pc=gHL();T+=4;return;} if(o==0xF9){sp=gHL();T+=6;return;}
        if(o==0xD9){u16 t=gBC();sBC(BC2);BC2=t;t=gDE();sDE(DE2);DE2=t;t=gHL();sHL(HL2);HL2=t;T+=4;return;} break;
    case 2:{u16 a=f16();T+=10;if(cond(y))pc=a;return;}
    case 3:if(y==0){pc=f16();T+=10;return;} if(y==1){cb();return;} if(y==2){u8 p=f8();out(A<<8|p,A);T+=11;return;}if(y==3){u8 p=f8();A=in(A<<8|p);T+=11;return;}
        if(y==5){u16 t=gDE();sDE(gHL());sHL(t);T+=4;return;} if(y==6){iff=0;T+=4;return;} if(y==7){iff=1;T+=4;return;} break;
    case 4:{u16 a=f16();T+=10;if(cond(y)){push(pc);pc=a;T+=7;}return;}
    case 5:if(!(o&8)){T+=11;push((o>>4&3)==3?A<<8|F:rp(o>>4&3));return;} if(o==0xCD){u16 a=f16();push(pc);pc=a;T+=17;return;} if(o==0xED){ed();return;} break;
    case 6:alu(y,f8());T+=7;return;
    case 7:push(pc);pc=o&0x38;T+=11;return;}
    die("op",o);
}
static int label(const char *map,const char *n){ FILE*f=fopen(map,"r");char l[200];int a;char s[160];while(f&&fgets(l,200,f))if(sscanf(l,"%x: .%159s",&a,s)==2&&!strcmp(s,n)){fclose(f);return a;}fprintf(stderr,"no label %s\n",n);exit(1); }
static void cost(const char *n,unsigned long long t,unsigned long long r){ printf("%-22s %9llu T  %7.2f ms | with a wait state per read %9llu T  %7.2f ms\n",n,t,t/28000.0,t+r,(t+r)/28000.0); }
static void shot(const char *fn){
    FILE*f=fopen(fn,"wb");fprintf(f,"P6 320 256 255\n"); int sx=nr[0x16]|(nr[0x71]&1)<<8,sy=nr[0x17];
    for(int y=0;y<256;y++)for(int x=0;x<320;x++){ int X=(x+sx)%320,Y=(y+sy)&255; u8 p=0;
        if(l2on&&nr[0x70]==0x10&&x>=clip[0]*2&&x<=clip[1]*2+1&&y>=clip[2]&&y<=clip[3]) p=pg[nr[0x12]*2+(X>>5)][(X&31)<<8|Y];
        u8 h=pal[p*2],b=pal[p*2+1]&1; if(h==nr[0x14])h=b=0;
        fputc((h>>5)*255/7,f);fputc((h>>2&7)*255/7,f);fputc((((h&3)<<1)|b)*255/7,f);} fclose(f); }
int main(int n,char**v){
    FILE*f=fopen(v[1],"rb");u8 h[512];if(!f||fread(h,1,512,f)!=512)return 1; static const int first[6]={5,2,0,1,3,4};
    for(int i=0;i<112;i++){int b=i<6?first[i]:i;if(h[18+b])if(fread(pg[b*2],1,16384,f)!=16384)return 1;} fclose(f);
    u8 m[8]={255,255,10,11,4,5,0,1}; memcpy(mmu,m,8); sp=h[12]|h[13]<<8; pc=h[14]|h[15]<<8; clip[1]=255;clip[3]=191;
    for(int i=3;i<n;i++){
        if(!strcmp(v[i],"run")){unsigned long long e=T+atoll(v[++i])*LINE*312;while(T<e)step();}
        else if(!strcmp(v[i],"key"))keyheld=v[++i][0]; else if(!strcmp(v[i],"nokey"))keyheld=0;
        else if(!strcmp(v[i],"shot"))shot(v[++i]);
        else if(!strcmp(v[i],"time")){int a=label(v[2],v[i+1]),b=label(v[2],v[i+2]);while(pc!=a)step();unsigned long long t=T,r=rd;while(pc!=b)step();char s[80];snprintf(s,80,"%s..%s",v[i+1],v[i+2]);cost(s,T-t,rd-r);i+=2;}
        else if(!strcmp(v[i],"peek"))printf("%s = %d\n",v[i+1],*at(label(v[2],v[i+1]))),i++;
        else if(!strcmp(v[i],"loadp")||!strcmp(v[i],"dumpp")){int w=v[i][0]=='l',p=atoi(v[i+1]),off=atoi(v[i+2]),len=atoi(v[i+3]);FILE*g=fopen(v[i+4],w?"rb":"wb");if(!g)return 3;
            for(int k=0;k<len;k++){u8*q=&pg[p+(off+k)/8192][(off+k)%8192];if(w)*q=(u8)fgetc(g);else fputc(*q,g);}fclose(g);i+=4;}
        else if(!strcmp(v[i],"loadv")||!strcmp(v[i],"dumpv")){int w=v[i][0]=='l',a=label(v[2],v[i+1]),len=atoi(v[i+2]);FILE*g=fopen(v[i+3],w?"rb":"wb");if(!g)return 3;
            for(int k=0;k<len;k++){if(w)*at(a+k)=(u8)fgetc(g);else fputc(*at(a+k),g);}fclose(g);i+=3;}
        else if(!strcmp(v[i],"slot")){nextreg(0x50+atoi(v[i+1]),(u8)atoi(v[i+2]));i+=2;}
        else if(!strcmp(v[i],"call")){u16 p=pc,s=sp;push(0xFFFF);pc=label(v[2],v[++i]);unsigned long long t=T,r=rd;while(pc!=0xFFFF)step();cost(v[i],T-t,rd-r);pc=p;sp=s;}
        else return 2; }
}
