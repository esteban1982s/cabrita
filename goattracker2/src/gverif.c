// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
// Cabrita: 6502 player emulation for measuring and rendering exported .sid files.
// Licence: GPL v2 or later (like GoatTracker).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "gverif.h"

// ------------------------------------------------------------------ 6502

typedef struct
{
  uint8_t mem[65536];
  uint16_t pc;
  uint8_t a, x, y, s, p;
  long cyc;          // cycles since the call started
  long base;         // absolute cycle of the call
  int sidbase;
  int sidbase2;      // Cabrita: segundo SID (0 = no hay)
  verif_writefn onwrite;
  void *user;
  long nwrites;
} CPU;

enum { FC = 1, FZ = 2, FI = 4, FD = 8, FB = 16, FU = 32, FV = 64, FN = 128 };

static inline uint8_t rd(CPU *c, uint16_t a) { return c->mem[a]; }
static inline void wr(CPU *c, uint16_t a, uint8_t v)
{
  if ((a & 0xffe0) == c->sidbase && (a & 0x1f) < 25)
  {
    c->nwrites++;
    if (c->onwrite) c->onwrite(c->user, c->base + c->cyc, a & 0x1f, v);
  }
  else if (c->sidbase2 && (a & 0xffe0) == c->sidbase2 && (a & 0x1f) < 25)
  {
    c->nwrites++;
    if (c->onwrite) c->onwrite(c->user, c->base + c->cyc, 0x20 | (a & 0x1f), v);
  }
  c->mem[a] = v;
}
static inline void setnz(CPU *c, uint8_t v) { c->p = (c->p & ~(FN | FZ)) | (v & FN) | (v ? 0 : FZ); }
static inline void push(CPU *c, uint8_t v) { c->mem[0x100 + c->s--] = v; }
static inline uint8_t pull(CPU *c) { return c->mem[0x100 + ++c->s]; }
static inline uint16_t rd16(CPU *c, uint16_t a) { return rd(c, a) | (rd(c, (uint16_t)(a + 1)) << 8); }
static inline uint16_t rd16zp(CPU *c, uint8_t a) { return rd(c, a) | (rd(c, (uint8_t)(a + 1)) << 8); }

static void adc(CPU *c, uint8_t v)
{
  int cin = c->p & FC;
  if (c->p & FD)
  {
    int lo = (c->a & 15) + (v & 15) + cin, hi = (c->a >> 4) + (v >> 4);
    if (lo > 9) { lo += 6; hi++; }
    int bin = c->a + v + cin;
    c->p &= ~(FN | FZ | FV | FC);
    if (!(bin & 0xff)) c->p |= FZ;
    if (hi & 8) c->p |= FN;
    if (~(c->a ^ v) & (c->a ^ (hi << 4)) & 0x80) c->p |= FV;
    if (hi > 9) hi += 6;
    if (hi > 15) c->p |= FC;
    c->a = ((hi << 4) | (lo & 15)) & 0xff;
    return;
  }
  int r = c->a + v + cin;
  c->p &= ~(FC | FV);
  if (r > 0xff) c->p |= FC;
  if (~(c->a ^ v) & (c->a ^ r) & 0x80) c->p |= FV;
  c->a = r; setnz(c, c->a);
}

static void sbc(CPU *c, uint8_t v)
{
  if (c->p & FD)
  {
    int b = 1 - (c->p & FC);
    int lo = (c->a & 15) - (v & 15) - b, hi = (c->a >> 4) - (v >> 4);
    int bin = c->a - v - b;
    if (lo < 0) { lo -= 6; hi--; }
    if (hi < 0) hi -= 6;
    c->p &= ~(FN | FZ | FV | FC);
    if (!(bin & 0x100)) c->p |= FC;
    if ((c->a ^ v) & (c->a ^ bin) & 0x80) c->p |= FV;
    if (!(bin & 0xff)) c->p |= FZ;
    if (bin & 0x80) c->p |= FN;
    c->a = ((hi << 4) | (lo & 15)) & 0xff;
    return;
  }
  adc(c, v ^ 0xff);
}

static inline void cmp(CPU *c, uint8_t r, uint8_t v)
{
  int d = r - v;
  c->p = (c->p & ~FC) | (r >= v ? FC : 0);
  setnz(c, d & 0xff);
}

// base cycle counts (legal opcodes); 0 = illegal
static const uint8_t cycles[256] = {
  7,6,0,0,0,3,5,0,3,2,2,0,0,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0,
  6,6,0,0,3,3,5,0,4,2,2,0,4,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0,
  6,6,0,0,0,3,5,0,3,2,2,0,3,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0,
  6,6,0,0,0,3,5,0,4,2,2,0,5,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0,
  0,6,0,0,3,3,3,0,2,0,2,0,4,4,4,0, 2,6,0,0,4,4,4,0,2,5,2,0,0,5,0,0,
  2,6,2,0,3,3,3,0,2,2,2,0,4,4,4,0, 2,5,0,0,4,4,4,0,2,4,2,0,4,4,4,0,
  2,6,0,0,3,3,5,0,2,2,2,0,4,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0,
  2,6,0,0,3,3,5,0,2,2,2,0,4,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0 };

// runs a subroutine until it returns; returns cycles, or -1 if it runs away
static long call(CPU *c, uint16_t addr, uint8_t a)
{
  c->a = a; c->x = c->y = 0; c->p = FU | FI; c->s = 0xff; c->cyc = 0;
  c->s = 0xfd; c->mem[0x1fe] = 0xff; c->mem[0x1ff] = 0xff;   // the final RTS returns to $FFFF + 1 = $0000
  c->pc = addr;
  while (c->cyc < 2000000)
  {
    if (c->pc == 0x0000 && c->s == 0xff) return c->cyc;
    uint8_t op = rd(c, c->pc++);
    int cy = cycles[op];
    uint16_t ea = 0; uint8_t v;
    if (!cy) return -1;
    #define IMM   (ea = c->pc++)
    #define ZP    (ea = rd(c, c->pc++))
    #define ZPX   (ea = (uint8_t)(rd(c, c->pc++) + c->x))
    #define ZPY   (ea = (uint8_t)(rd(c, c->pc++) + c->y))
    #define ABS   (ea = rd16(c, c->pc), c->pc += 2)
    #define ABSX(pen) do { uint16_t b_ = rd16(c, c->pc); c->pc += 2; ea = b_ + c->x; if (pen && ((b_ ^ ea) & 0xff00)) cy++; } while (0)
    #define ABSY(pen) do { uint16_t b_ = rd16(c, c->pc); c->pc += 2; ea = b_ + c->y; if (pen && ((b_ ^ ea) & 0xff00)) cy++; } while (0)
    #define INDX  (ea = rd16zp(c, (uint8_t)(rd(c, c->pc++) + c->x)))
    #define INDY(pen) do { uint16_t b_ = rd16zp(c, rd(c, c->pc++)); ea = b_ + c->y; if (pen && ((b_ ^ ea) & 0xff00)) cy++; } while (0)
    #define BR(cond) do { int8_t o_ = (int8_t)rd(c, c->pc++); if (cond) { uint16_t t_ = c->pc + o_; cy += 1 + (((t_ ^ c->pc) & 0xff00) ? 1 : 0); c->pc = t_; } } while (0)
    // read-type operations by addressing mode (group 1 layout)
    switch (op)
    {
      // loads
      case 0xa9: IMM; c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xa5: ZP;  c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xb5: ZPX; c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xad: ABS; c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xbd: ABSX(1); c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xb9: ABSY(1); c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xa1: INDX; c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xb1: INDY(1); c->a = rd(c, ea); setnz(c, c->a); break;
      case 0xa2: IMM; c->x = rd(c, ea); setnz(c, c->x); break;
      case 0xa6: ZP;  c->x = rd(c, ea); setnz(c, c->x); break;
      case 0xb6: ZPY; c->x = rd(c, ea); setnz(c, c->x); break;
      case 0xae: ABS; c->x = rd(c, ea); setnz(c, c->x); break;
      case 0xbe: ABSY(1); c->x = rd(c, ea); setnz(c, c->x); break;
      case 0xa0: IMM; c->y = rd(c, ea); setnz(c, c->y); break;
      case 0xa4: ZP;  c->y = rd(c, ea); setnz(c, c->y); break;
      case 0xb4: ZPX; c->y = rd(c, ea); setnz(c, c->y); break;
      case 0xac: ABS; c->y = rd(c, ea); setnz(c, c->y); break;
      case 0xbc: ABSX(1); c->y = rd(c, ea); setnz(c, c->y); break;
      // stores
      case 0x85: ZP;  wr(c, ea, c->a); break;
      case 0x95: ZPX; wr(c, ea, c->a); break;
      case 0x8d: ABS; wr(c, ea, c->a); break;
      case 0x9d: ABSX(0); wr(c, ea, c->a); break;
      case 0x99: ABSY(0); wr(c, ea, c->a); break;
      case 0x81: INDX; wr(c, ea, c->a); break;
      case 0x91: INDY(0); wr(c, ea, c->a); break;
      case 0x86: ZP;  wr(c, ea, c->x); break;
      case 0x96: ZPY; wr(c, ea, c->x); break;
      case 0x8e: ABS; wr(c, ea, c->x); break;
      case 0x84: ZP;  wr(c, ea, c->y); break;
      case 0x94: ZPX; wr(c, ea, c->y); break;
      case 0x8c: ABS; wr(c, ea, c->y); break;
      // ALU: ORA AND EOR ADC CMP SBC
      #define ALU(base, body) \
        case base + 0x09: IMM; v = rd(c, ea); body; break; \
        case base + 0x05: ZP;  v = rd(c, ea); body; break; \
        case base + 0x15: ZPX; v = rd(c, ea); body; break; \
        case base + 0x0d: ABS; v = rd(c, ea); body; break; \
        case base + 0x1d: ABSX(1); v = rd(c, ea); body; break; \
        case base + 0x19: ABSY(1); v = rd(c, ea); body; break; \
        case base + 0x01: INDX; v = rd(c, ea); body; break; \
        case base + 0x11: INDY(1); v = rd(c, ea); body; break;
      ALU(0x00, c->a |= v; setnz(c, c->a))
      ALU(0x20, c->a &= v; setnz(c, c->a))
      ALU(0x40, c->a ^= v; setnz(c, c->a))
      ALU(0x60, adc(c, v))
      ALU(0xc0, cmp(c, c->a, v))
      ALU(0xe0, sbc(c, v))
      case 0xe0: IMM; cmp(c, c->x, rd(c, ea)); break;
      case 0xe4: ZP;  cmp(c, c->x, rd(c, ea)); break;
      case 0xec: ABS; cmp(c, c->x, rd(c, ea)); break;
      case 0xc0: IMM; cmp(c, c->y, rd(c, ea)); break;
      case 0xc4: ZP;  cmp(c, c->y, rd(c, ea)); break;
      case 0xcc: ABS; cmp(c, c->y, rd(c, ea)); break;
      case 0x24: ZP;  v = rd(c, ea); c->p = (c->p & ~(FN | FV | FZ)) | (v & (FN | FV)) | ((c->a & v) ? 0 : FZ); break;
      case 0x2c: ABS; v = rd(c, ea); c->p = (c->p & ~(FN | FV | FZ)) | (v & (FN | FV)) | ((c->a & v) ? 0 : FZ); break;
      // read-modify-write: ASL ROL LSR ROR INC DEC
      #define RMW(base, body) \
        case base + 0x06: ZP;  v = rd(c, ea); body; wr(c, ea, v); break; \
        case base + 0x16: ZPX; v = rd(c, ea); body; wr(c, ea, v); break; \
        case base + 0x0e: ABS; v = rd(c, ea); body; wr(c, ea, v); break; \
        case base + 0x1e: ABSX(0); v = rd(c, ea); body; wr(c, ea, v); break;
      #define ASL_ { c->p = (c->p & ~FC) | (v >> 7); v <<= 1; setnz(c, v); }
      #define ROL_ { int o_ = c->p & FC; c->p = (c->p & ~FC) | (v >> 7); v = (v << 1) | o_; setnz(c, v); }
      #define LSR_ { c->p = (c->p & ~FC) | (v & 1); v >>= 1; setnz(c, v); }
      #define ROR_ { int o_ = c->p & FC; c->p = (c->p & ~FC) | (v & 1); v = (v >> 1) | (o_ << 7); setnz(c, v); }
      RMW(0x00, ASL_) RMW(0x20, ROL_) RMW(0x40, LSR_) RMW(0x60, ROR_)
      RMW(0xc0, { v--; setnz(c, v); }) RMW(0xe0, { v++; setnz(c, v); })
      case 0x0a: v = c->a; ASL_; c->a = v; break;
      case 0x2a: v = c->a; ROL_; c->a = v; break;
      case 0x4a: v = c->a; LSR_; c->a = v; break;
      case 0x6a: v = c->a; ROR_; c->a = v; break;
      // registers
      case 0xaa: c->x = c->a; setnz(c, c->x); break;
      case 0xa8: c->y = c->a; setnz(c, c->y); break;
      case 0x8a: c->a = c->x; setnz(c, c->a); break;
      case 0x98: c->a = c->y; setnz(c, c->a); break;
      case 0xba: c->x = c->s; setnz(c, c->x); break;
      case 0x9a: c->s = c->x; break;
      case 0xe8: c->x++; setnz(c, c->x); break;
      case 0xc8: c->y++; setnz(c, c->y); break;
      case 0xca: c->x--; setnz(c, c->x); break;
      case 0x88: c->y--; setnz(c, c->y); break;
      // flags
      case 0x18: c->p &= ~FC; break;  case 0x38: c->p |= FC; break;
      case 0x58: c->p &= ~FI; break;  case 0x78: c->p |= FI; break;
      case 0xb8: c->p &= ~FV; break;  case 0xd8: c->p &= ~FD; break;
      case 0xf8: c->p |= FD; break;
      case 0xea: break;
      // stack
      case 0x48: push(c, c->a); break;
      case 0x68: c->a = pull(c); setnz(c, c->a); break;
      case 0x08: push(c, c->p | FB | FU); break;
      case 0x28: c->p = pull(c) | FU; break;
      // jumps
      case 0x4c: c->pc = rd16(c, c->pc); break;
      case 0x6c: { uint16_t p_ = rd16(c, c->pc); c->pc = rd(c, p_) | (rd(c, (p_ & 0xff00) | ((p_ + 1) & 0xff)) << 8); break; }
      case 0x20: { uint16_t t_ = rd16(c, c->pc); c->pc++; push(c, c->pc >> 8); push(c, c->pc & 0xff); c->pc = t_; break; }
      case 0x60: { uint16_t l_ = pull(c); c->pc = (l_ | (pull(c) << 8)) + 1; break; }
      case 0x40: { c->p = pull(c) | FU; uint16_t l_ = pull(c); c->pc = l_ | (pull(c) << 8); break; }
      case 0x00: c->cyc += cy; return c->cyc;            // BRK ends the call
      // branches
      case 0x10: BR(!(c->p & FN)); break; case 0x30: BR(c->p & FN); break;
      case 0x50: BR(!(c->p & FV)); break; case 0x70: BR(c->p & FV); break;
      case 0x90: BR(!(c->p & FC)); break; case 0xb0: BR(c->p & FC); break;
      case 0xd0: BR(!(c->p & FZ)); break; case 0xf0: BR(c->p & FZ); break;
      default: return -1;
    }
    c->cyc += cy;
  }
  return -1;
}

// ------------------------------------------------------------------ envelope (as reSID)

static const int rateper[16] = { 9, 32, 63, 95, 149, 220, 267, 313, 392, 977, 1954, 3126, 3907, 11720, 19532, 31251 };
enum { ATTACK, DECAY, RELEASE };

typedef struct
{
  int rc, rp, ec, ecp, env, state, hold, gate, a, d, s, r;
  long t;
  long pend;           // cycle of a gate-on waiting for the first attack step (-1: none)
  long pendframe;
} ENV;

// Cabrita: one located delayed attack (voice, frame of the gate-on)
static void addevent(VERIFRESULT *r, int ch, char kind, long cycle)
{
  if (r->nev >= VERIF_MAXEV) return;
  long f = r->cpf ? (cycle - r->initcycles) / r->cpf : 0;
  r->evvoice[r->nev] = ch; r->evkind[r->nev] = kind; r->evframe[r->nev] = f < 0 ? 0 : f;
  r->nev++;
}

typedef struct { VERIFRESULT *r; double cpfsec; } ENVCTX;

static void env_init(ENV *e)
{
  memset(e, 0, sizeof *e);
  e->rp = rateper[0]; e->ecp = 1; e->state = RELEASE; e->hold = 1; e->pend = -1;
}

static void env_clock(ENV *e, long now, int ch, VERIFRESULT *r)
{
  long dt = now - e->t;
  e->t = now;
  int step = e->rp - e->rc;
  if (step <= 0) step += 0x7fff;
  while (dt)
  {
    if (dt < step)
    {
      e->rc += dt;
      if (e->rc & 0x8000) e->rc = (e->rc + 1) & 0x7fff;
      return;
    }
    long now0 = now - dt + step;
    e->rc = 0; dt -= step;
    if (e->state == ATTACK || (e->ec + 1) == e->ecp)
    {
      e->ec = 0;
      if (e->hold) { step = e->rp; continue; }
      if (e->state == ATTACK)
      {
        if (e->pend >= 0)
        {
          long delay = now0 - e->pend;
          r->attacks[ch]++;
          if (delay > r->maxdelay[ch]) r->maxdelay[ch] = delay;
          if (delay > 500)
          {
            if (r->nfirstlate[ch] < 4) r->firstlate[ch][r->nfirstlate[ch]++] = (double)e->pend / r->clock;
            r->late[ch]++;
            addevent(r, ch, 'd', e->pend);
          }
          e->pend = -1;
        }
        e->env = (e->env + 1) & 0xff;
        if (e->env == 0xff) { e->state = DECAY; e->rp = rateper[e->d]; }
      }
      else if (e->state == DECAY) { if (e->env != e->s * 0x11) e->env--; }
      else e->env = (e->env - 1) & 0xff;
      switch (e->env)
      {
        case 0xff: e->ecp = 1; break;
        case 0x5d: e->ecp = 2; break;
        case 0x36: e->ecp = 4; break;
        case 0x1a: e->ecp = 8; break;
        case 0x0e: e->ecp = 16; break;
        case 0x06: e->ecp = 30; break;
        case 0x00: e->ecp = 1; e->hold = 1; break;
      }
    }
    else e->ec++;
    step = e->rp;
  }
}

static void env_write(ENV *e, int reg, int v, long now)
{
  if (reg == 4)
  {
    int g = v & 1;
    if (!e->gate && g) { e->state = ATTACK; e->rp = rateper[e->a]; e->hold = 0; e->pend = now; }
    else if (e->gate && !g) { e->state = RELEASE; e->rp = rateper[e->r]; e->pend = -1; }
    e->gate = g;
  }
  else if (reg == 5)
  {
    e->a = v >> 4; e->d = v & 15;
    if (e->state == ATTACK) e->rp = rateper[e->a];
    else if (e->state == DECAY) e->rp = rateper[e->d];
  }
  else if (reg == 6)
  {
    e->s = v >> 4; e->r = v & 15;
    if (e->state == RELEASE) e->rp = rateper[e->r];
  }
}

typedef struct
{
  ENV env[6];
  int voices;
  VERIFRESULT *r;
  verif_writefn onwrite;
  void *user;
} WCTX;

static void onwrite(void *u, long cycle, int reg, int v)
{
  WCTX *w = (WCTX *)u;
  for (int ch = 0; ch < w->voices; ch++) env_clock(&w->env[ch], cycle, ch, w->r);
  if (reg < 21) env_write(&w->env[reg / 7], reg % 7, v, cycle);
  else if (reg >= 0x20 && reg < 0x20 + 21) env_write(&w->env[3 + (reg - 0x20) / 7], (reg - 0x20) % 7, v, cycle);
  if (w->onwrite) w->onwrite(w->user, cycle, reg, v);
}

// ------------------------------------------------------------------ state hashing (song length)

int verif_findloop = 1;

static uint64_t hashmem(const uint8_t *m)
{
  uint64_t h = 1469598103934665603ULL;
  for (int a = 0; a < 65536; a++)
  {
    if (a >= 0x100 && a < 0x200) continue;           // stack
    if (a >= 0xd000 && a < 0xe000) continue;         // I/O
    h = (h ^ m[a]) * 1099511628211ULL;
  }
  return h;
}

static int cmplong(const void *a, const void *b)
{
  long x = *(const long *)a, y = *(const long *)b;
  return (x > y) - (x < y);
}

int verif_sid(const unsigned char *d, int len, double maxseconds, VERIFRESULT *r,
              verif_writefn userwrite, void *user)
{
  memset(r, 0, sizeof *r);
  if (len < 0x76 || (memcmp(d, "PSID", 4) && memcmp(d, "RSID", 4))) { r->error = 1; return 0; }
  r->version = (d[4] << 8) | d[5];
  int off = (d[6] << 8) | d[7];
  r->loadaddr = (d[8] << 8) | d[9];
  r->initaddr = (d[10] << 8) | d[11];
  r->playaddr = (d[12] << 8) | d[13];
  r->songs = (d[14] << 8) | d[15];
  r->startsong = (d[16] << 8) | d[17];
  r->flags = (r->version >= 2 && len >= 0x78) ? ((d[0x76] << 8) | d[0x77]) : 0;
  if (off >= len) { r->error = 1; return 0; }
  const unsigned char *body = d + off; int blen = len - off;
  if (!r->loadaddr) { r->loadaddr = body[0] | (body[1] << 8); body += 2; blen -= 2; }
  if (!r->initaddr) r->initaddr = r->loadaddr;
  r->datalen = blen;
  r->ntsc = ((r->flags >> 2) & 3) == 2;
  r->model8580 = ((r->flags >> 4) & 3) == 2;
  r->clock = r->ntsc ? 1022727 : 985248;
  r->sidaddr = 0xd400;
  // Cabrita: PSID v3, segundo SID en $Dxx0 (byte $7A), $D420–$D7E0 o $DE00–$DFE0
  r->sid2addr = 0;
  if (r->version >= 3 && len > 0x7a && d[0x7a])
  {
    int a2 = 0xd000 | (d[0x7a] << 4);
    if ((a2 >= 0xd420 && a2 < 0xd800) || (a2 >= 0xde00)) r->sid2addr = a2;
  }
  r->voices = r->sid2addr ? 6 : 3;

  CPU *c = calloc(1, sizeof(CPU));
  WCTX *w = calloc(1, sizeof(WCTX));
  if (r->loadaddr + blen > 65536) blen = 65536 - r->loadaddr;
  memcpy(c->mem + r->loadaddr, body, blen);
  c->sidbase = 0xd400;
  c->sidbase2 = r->sid2addr;
  w->voices = r->voices;
  for (int ch = 0; ch < 6; ch++) env_init(&w->env[ch]);
  w->r = r; w->onwrite = userwrite; w->user = user;
  c->onwrite = onwrite; c->user = w;

  c->base = 0;
  r->initcycles = call(c, r->initaddr, (r->startsong ? r->startsong : 1) - 1);
  if (r->initcycles < 0 || !r->playaddr) { r->error = 2; free(c); free(w); return 0; }
  // PSID speed bit of the song: 0 = video frame, 1 = CIA timer (KERNAL default if the
  // init does not set it: $4295 NTSC, $4025 PAL)
  int s0 = (r->startsong ? r->startsong : 1) - 1;
  unsigned long speed = ((unsigned long)d[18] << 24) | (d[19] << 16) | (d[20] << 8) | d[21];
  int usecia = (s0 < 32) ? (speed >> s0) & 1 : 1;
  int cia = c->mem[0xdc04] | (c->mem[0xdc05] << 8);
  if (usecia) r->cpf = (cia ? cia : (r->ntsc ? 0x4295 : 0x4025)) + 1;
  else r->cpf = r->ntsc ? 17095 : 19656;

  long maxframes = (long)(maxseconds * r->clock / r->cpf);
  long *cyc = malloc(sizeof(long) * (maxframes + 1));
  // hash table: state hash -> frame
  long hsize = 1; while (hsize < maxframes * 2 + 16) hsize <<= 1;
  uint64_t *hk = calloc(hsize, sizeof(uint64_t));
  long *hv = malloc(sizeof(long) * hsize);
  long total = 0; double sum = 0;
  r->loopstart = r->loopend = -1;
  for (long f = 0; f < maxframes; f++)
  {
    uint64_t h = hashmem(c->mem) | 1;
    long slot = (long)(h & (hsize - 1));
    while (hk[slot] && hk[slot] != h) slot = (slot + 1) & (hsize - 1);
    if (hk[slot] == h && verif_findloop) { r->loopstart = hv[slot]; r->loopend = f; break; }
    hk[slot] = h; hv[slot] = f;
    c->base = f * r->cpf + r->initcycles;
    long n = call(c, r->playaddr, 0);
    if (n < 0) { r->error = 2; break; }
    cyc[total++] = n; sum += n;
  }
  r->frames = total;
  long end = total * r->cpf + r->initcycles;
  for (int ch = 0; ch < r->voices; ch++) env_clock(&w->env[ch], end, ch, r);
  if (total)
  {
    r->avgcycles = sum / total;
    qsort(cyc, total, sizeof(long), cmplong);
    r->maxcycles = cyc[total - 1];
    r->p99cycles = cyc[(long)(total * 0.99)];
  }
  // a loop is silent if no gate is on at its end and all envelopes have died out
  r->silentend = r->loopend >= 0;
  for (int ch = 0; ch < r->voices; ch++) if (w->env[ch].gate || w->env[ch].env) r->silentend = 0;
  free(cyc); free(hk); free(hv); free(c); free(w);
  return r->error == 0;
}
