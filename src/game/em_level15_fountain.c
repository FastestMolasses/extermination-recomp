/* Level-15 rising hazard and child bodies, from the decomp C. UNWIRED.
 * External calls require typed workers; borrowed memory is never retained. */
#include "em_level15_fountain_internal.h"
#define B(a) l15f_u8(o,(a))
#define H(a) l15f_u16(o,(a))
#define SH(a) l15f_s16(o,(a))
#define R(a) l15f_u32(o,(a))
#define W(a,v) l15f_w32(o,(a),(v))
#define WB(a,v) l15f_w8(o,(a),(v))
#define WH(a,v) l15f_w16(o,(a),(v))
#define F(v) l15f_bits(v)
#define C(fn,...) do { if (l15f_c_##fn(o, __VA_ARGS__)) return 0; } while (0)

static uint32_t e001BECC0(L15F *o, uint32_t self)
{
    uint32_t state=B(self+4),work=self+0x1F0,player=0x8102B0,spawn=0,step,value,charge,cooldown;
    int32_t r=0,hit=0,timer;
    switch (state) {
    case 0:
        W(self+0xB4,L15F_ADD(R(self+0xB4),F(0.8f)));
        W(0x700038A0,0); W(0x700038A4,0); W(0x700038A8,0); W(0x700038AC,F(1.0f));
        C(001BEAC0,self,0x700038A0,100,0,&spawn); W(self+0x20,spawn);
        if (!R(self+0x20)) { WB(self+4,3); return 0; }
        C(001BEB70,self); C(001D0C80,self,R(0x28A500),&r);
        if (!r) {
            C(001D0D40,self,0x24E960,0x65,1); WH(work+2,0); C(001C62C0,self);
            W(self+0x58,R(0x28A504)); WB(self,1); W(self+0x30,0x275620); W(work+0x18,0x275628);
            WB(self+4,1); WH(work,0); WH(self+0x34,60); W(self+0x38,0); WB(self+0xB,0); W(work+0x1C,0);
        }
        return 0;
    case 1:
        C(001B17A0,self); WB(self+1,1); step=B(self+5);
        switch (step) {
        case 0:
            C(001BE5F0,player,self,work,&r);
            if (r) {
                C(00187EC0,8,0);
                if (!L15F_LT(R(player+0x38),F(0.4f))) {
                    WB(self+5,B(self+5)+1); W(self+0x38,0); C(001FBD50,self,0x435,0,F(300.0f));
                    C(001BEC40,self,work,1);
                } else C(001BEC40,self,work,0);
            } else C(001BEC40,self,work,0);
            break;
        case 1:
            C(001BEC40,self,work,1); value=L15F_ADD(R(self+0x38),F(0.6f)); W(self+0x38,value);
            if (L15F_LT(F(12.0f),value)) { W(self+0x38,F(12.0f)); WB(self+5,B(self+5)+1); WH(self+0x28,40); }
            C(001BE5F0,player,self,work,&r);
            if (r) {
                C(00187EC0,8,0);
                if (L15F_LT(F(4.0f),R(self+0x38)) && B(player)==1) {
                    W(player+0x224,F(5.0f)); WB(player,3); C(001EFD90,(int32_t)0x80000023,player+0xA0,player+0xC0);
                }
            }
            break;
        case 2:
            C(001BE5F0,player,self,work,&hit);
            if (hit) {
                C(00187EC0,8,0);
                if (B(player)==1) { W(player+0x224,F(5.0f)); WB(player,3); C(001EFD90,(int32_t)0x80000023,player+0xA0,player+0xC0); }
            }
            C(001BEC40,self,work,1); timer=SH(self+0x28);
            if (!timer) {
                if (!hit || L15F_LT(R(player+0x38),F(0.4f))) { WB(self+5,B(self+5)+1); C(001FBD50,self,0x436,0,F(300.0f)); }
            } else WH(self+0x28,(uint32_t)(timer-1));
            break;
        case 3:
            C(001BE5F0,player,self,work,&r); if (r) C(00187EC0,8,0);
            C(001BEC40,self,work,0); value=L15F_SUB(R(self+0x38),F(0.4f)); W(self+0x38,value);
            if (L15F_LT(value,0)) { W(self+0x38,0); WB(self+5,0); }
            break;
        default: break;
        }
        cooldown=R(work+0x1C); if (cooldown) W(work+0x1C,cooldown-1);
        charge=H(self+0x36);
        if (charge) {
            if (charge&0x5000) {
                if (!R(work+0x1C)) {
                    W(work+0x1C,60); if (H(self+0x36)&0x4000) C(001EFE00,(int32_t)0x80000027,self);
                } else WH(self+0x36,0);
            }
            timer=SH(self+0x36)&0xFFF; WH(self+0x34,(uint32_t)(SH(self+0x34)-timer));
            if (SH(self+0x34)<=0) {
                WB(self,2); WH(self+0x34,0); WB(self+4,2); WB(self+5,0);
                C(001C1500,self,0,F(20.0f),F(20.0f),F(10.0f));
                C(001FBD50,self,0x15D,0,F(300.0f)); C(001FBD50,self,0x43A,0,F(300.0f));
            } else { WB(self,1); WH(self+0x36,0); }
        }
        C(001C6380,self); C(001D0D60,R(self+0x90),F(1.0f),&r); WH(work,(uint32_t)r);
        C(001B17A0,self); (void)l15f_method(o,self); return 0;
    case 2:
        C(001C1570,self,&r); if (r) { WB(self+4,3); W(self+0x38,0); }
        value=L15F_SUB(R(self+0x64),F(0.01f)); W(self+0x64,value);
        if (L15F_LT(value,0)) W(self+0x64,0);
        value=L15F_SUB(R(self+0x38),F(0.4f)); W(self+0x38,value);
        if (L15F_LT(value,0)) W(self+0x38,0);
        W(self+0xB4,L15F_SUB(R(self+0xB4),F(0.01f)));
        C(001BEC40,self,work,0); C(001D0D60,R(self+0x90),F(1.0f),&r); WH(work,(uint32_t)r); C(001C6380,self);
        if (!L15F_EQ(R(self+0x64),0)) (void)l15f_method(o,self);
        break;
    case 3:
        C(001AF890,R(self+0x90)); C(001B1190,(int32_t)B(self+0x9A)); C(001AFC10,self); break;
    default: break;
    }
    return 0;
}

static uint32_t e001BF3C0(L15F *o, uint32_t self)
{
    uint32_t state=B(self+4),parent=R(self+0x20),value,kind,other;
    int32_t r=0,model;
    if (state==2 || state==3) { C(001AFC10,self); return 0; }
    if (state!=0 && state!=1) return 0;
    if (!state) {
        if (B(parent+4)==3) { WB(self+4,3); return 0; }
        model=SH(0x275630+B(self+0xD)*2); C(001B1020,self,model,-1,0,&r);
        kind=B(self+0xD);
        if (kind==1) W(self+0xA4,L15F_SUB(R(self+0xA4),F(3.0f)));
        else if (kind==2) W(self+0xA4,L15F_SUB(R(self+0xA4),F(6.0f)));
    }
    other=B(parent+4);
    if (other==3) { WB(self+4,3); return 0; }
    if (other==2 && L15F_EQ(R(parent+0x38),0)) WB(self+4,3);
    kind=B(self+0xD); value=R(parent+0x38);
    switch (kind) {
    case 0: if (L15F_LT(F(6.0f),value)) value=F(6.0f); break;
    case 1: if (L15F_LT(F(9.0f),value)) value=F(9.0f); break;
    case 2: if (L15F_LT(F(12.0f),value)) value=F(12.0f); break;
    default: break;
    }
    W(self+0xB4,L15F_ADD(R(self+0xA4),value)); C(001C6380,self); (void)l15f_method(o,self); return 0;
}

/* 001C1500(self, kind; f12, f13, f14) (byte-matched decomp C): the
 * particle emitter's set-up over the work block p = self + 0x1F0: the kind
 * +0x22C, +0x210 = 0, +0x214 = 1.0, p+0x34 = a rand() seed, p+0x38 = 0 (the
 * tick) and p+0x28 / +0x2C / +0x30 = f12 / f13 / f14. */
static uint32_t e001C1500(L15F *o, uint32_t self, int32_t kind, uint32_t f12, uint32_t f13, uint32_t f14)
{
    const uint32_t p=self+0x1F0;
    int32_t seed=0;
    W(self+0x22C,(uint32_t)kind); W(self+0x210,0); W(self+0x214,F(1.0f));
    C(00122BB8,&seed);
    W(p+0x34,(uint32_t)seed); W(p+0x38,0); W(p+0x28,f12); W(p+0x2C,f13); W(p+0x30,f14);
    return 0;
}

/* A rand()-style word scaled to [0, 1): its cvt.s.w over 2^31. */
static uint32_t l15f_unit(int32_t word) { return L15F_DIV(L15F_CVT_S_W(word),0x4F000000u); }

/* 001C1570(self) (byte-matched decomp C; frame 0x110 below the caller's
 * sp): the emitter's step, on the kind +0x22C, the work block p = self +
 * 0x1F0 and its tick p+0x38. Kind 0 (the fountain's burst, 001BECC0 state
 * 2): past 120 ticks the life p+0x24 falls by 1/90 and the step ends (1)
 * once it is below 0; otherwise the scratch frame 0x700036A0 = identity
 * moved to self+0xB0, a depth key from 001CCF70(self+0xB0), and four
 * particles, each from two fractions of the LCG seed (seed * 0x25 + 0xB,
 * reloaded from p+0x34 every tick, never stored): a radius p+0x20 + half
 * the first fraction wrapped to <= 2, the emit record D_00250E70 (+0x10 /
 * +0x18 = p+0x28 / p+0x2C times (i + 1) / 5, each less 5 after both are
 * stored, +0x2C = 32 * life, +0x3C = 0), 001CFB50(sp + 0x60, 0, frame;
 * radius, second fraction, 1.0, 0.1, p+0x30) and 001CFBE0(key, 1,
 * D_00250E70, sp + 0x60, 1); then p+0x20 += 0.01, wrapped to <= 2. Kind 1:
 * ends past 60 ticks; every fifth tick an offset from five rand() draws
 * (two angles, cos / sin, scaled by p+0x28 / p+0x2C) in self+0xD0's frame
 * and a spawn 001EFEB0(0x80000025, m) with m = identity turned by -pi/2,
 * times self+0xD0, rows scaled 1.2, translation the offset; the spawned
 * node's +0x38 = 0. */
static uint32_t e001C1570(L15F *o, uint32_t self, uint32_t sp, int32_t *done)
{
    const uint32_t p=self+0x1F0, frame=sp-0x110, buf=frame+0x60, vec=frame+0xC0, mtx=frame+0xD0;
    const uint32_t scratch=0x700036A0u, emit=0x00250E70u;
    uint32_t value,seed,frac,frac2,radius,t,ang0,ang1,trig=0,field,ent=0;
    int32_t key=0,draw=0,tick;
    *done=0;
    switch (R(self+0x22C)) {
    case 0:
        W(p+0x38,R(p+0x38)+1);
        if ((int32_t)R(p+0x38)>0x78) {
            value=L15F_SUB(R(p+0x24),F(0.011111111f)); W(p+0x24,value);
            if (L15F_LT(value,0)) { *done=1; return 0; }
        }
        C(001029C0,scratch); C(00102918,scratch,scratch,self+0xB0); C(001CCF70,self+0xB0,&key);
        seed=R(p+0x34);
        for (int32_t i=1;i<5;i++) {
            frac=L15F_ADD(L15F_DIV(L15F_CVT_S_W((seed>>16)&0xFFFFu),F(65535.0f)),F(0.0001f));
            seed=seed*0x25u+0xBu;
            radius=L15F_ADD(R(p+0x20),L15F_MUL(F(0.5f),frac));
            if (!L15F_LE(radius,F(2.0f))) radius=L15F_SUB(radius,F(1.0f));
            t=L15F_DIV(L15F_CVT_S_W((uint32_t)(i+1)),F(5.0f));
            W(emit+0x10,L15F_MUL(R(p+0x28),t));
            W(emit+0x18,L15F_MUL(R(p+0x2C),t));
            W(emit+0x10,L15F_SUB(R(emit+0x10),F(5.0f)));
            W(emit+0x18,L15F_SUB(R(emit+0x18),F(5.0f)));
            W(emit+0x2C,L15F_MUL(F(32.0f),R(p+0x24)));
            W(emit+0x3C,0);
            frac2=L15F_ADD(L15F_DIV(L15F_CVT_S_W((seed>>16)&0xFFFFu),F(65535.0f)),F(0.0001f));
            seed=seed*0x25u+0xBu;
            field=R(p+0x30);
            C(001CFB50,buf,0,scratch,radius,frac2,F(1.0f),F(0.1f),field);
            C(001CFBE0,key,1,emit,buf,1);
        }
        value=L15F_ADD(R(p+0x20),F(0.01f)); W(p+0x20,value);
        if (!L15F_LE(value,F(2.0f))) W(p+0x20,L15F_SUB(R(p+0x20),F(1.0f)));
        return 0;
    case 1:
        W(p+0x38,R(p+0x38)+1);
        tick=(int32_t)R(p+0x38);
        if (tick>0x3C) { *done=1; return 0; }
        if (tick%5) return 0;
        C(00122BB8,&draw); ang0=L15F_SUB(L15F_MUL(F(6.2831855f),l15f_unit(draw)),F(3.1415927f));
        C(00122BB8,&draw); ang1=L15F_MUL(F(0.5f),L15F_MUL(F(3.1415927f),l15f_unit(draw)));
        C(0011DE90,ang0,&trig); field=R(p+0x28);
        C(00122BB8,&draw); W(vec,L15F_MUL(L15F_MUL(field,trig),l15f_unit(draw)));
        C(0011DE90,ang1,&trig); field=R(p+0x2C);
        C(00122BB8,&draw); W(vec+4,L15F_MUL(L15F_MUL(field,trig),l15f_unit(draw)));
        C(0011E2A8,ang0,&trig); field=R(p+0x28);
        C(00122BB8,&draw); W(vec+8,L15F_MUL(L15F_MUL(field,trig),l15f_unit(draw)));
        W(vec+12,F(1.0f));
        C(001026A0,vec,self+0xD0,vec);
        C(001029C0,mtx); C(00102B08,mtx,mtx,F(-1.5707964f)); C(001026D0,mtx,self+0xD0,mtx);
        C(00102900,mtx,mtx,F(1.2f)); C(00102900,mtx+0x10,mtx+0x10,F(1.2f)); C(00102900,mtx+0x20,mtx+0x20,F(1.2f));
        C(00102948,mtx+0x30,vec);
        C(001EFEB0,(int32_t)0x80000025,mtx,&ent);
        if (ent) W(ent+0x38,0);
        return 0;
    default:
        return 0;
    }
}

int em_level15_fountain_001BECC0(const EmLevel15FountainHooks *h, uint32_t a0, EmLevel15FountainFault *fault)
{
    L15F o;
    if (l15f_begin(&o, h, fault)) return -1;
    (void)e001BECC0(&o, a0);
    return l15f_end(&o);
}

int em_level15_fountain_001BF3C0(const EmLevel15FountainHooks *h, uint32_t a0, EmLevel15FountainFault *fault)
{
    L15F o;
    if (l15f_begin(&o, h, fault)) return -1;
    (void)e001BF3C0(&o, a0);
    return l15f_end(&o);
}

int em_level15_fountain_001C1500(const EmLevel15FountainHooks *h, uint32_t a0, int32_t a1, float a2, float a3, float a4,
                                 EmLevel15FountainFault *fault)
{
    L15F o;
    if (l15f_begin(&o, h, fault)) return -1;
    (void)e001C1500(&o, a0, a1, l15f_bits(a2), l15f_bits(a3), l15f_bits(a4));
    return l15f_end(&o);
}

int em_level15_fountain_001C1570(const EmLevel15FountainHooks *h, uint32_t a0, uint32_t sp, int32_t *result,
                                 EmLevel15FountainFault *fault)
{
    L15F o;
    int32_t done = 0;
    if (!result) return -1;
    if (l15f_begin(&o, h, fault)) return -1;
    (void)e001C1570(&o, a0, sp, &done);
    if (l15f_end(&o)) return -1;
    *result = done;
    return 0;
}
