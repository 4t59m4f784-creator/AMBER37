/* SPDX-License-Identifier: GPL-3.0-only
 * SMKSYNTH 1.4.3 / OberVave UI helpers, see CREDITS.md.
 * The controller shares Amber's strip buffer only while the synth is stopped. */
#undef C_PANEL
#undef C_RED
#undef C_CREAM
#undef C_DIMT
#define C_PANEL RGB(14, 18, 28)                 /* blue-black */
#define C_CREAM RGB(226, 232, 240)              /* the legends: near white, a little cold */
#define C_AMBER RGB(255, 209, 66)               /* warm MIDI accents, separate from the synth LCD */
#define C_RED RGB(255, 161, 25)
#define C_RED_DIM RGB(62, 18, 14)
#define C_DIMT RGB(120, 142, 172)
#define C_RULE RGB(105, 79, 35)
#define C_KNOB RGB(38, 44, 56)
#define C_KNOB_HI RGB(155, 114, 42)

static const int16_t COS_Q8[72] = {
    256, 255, 252, 247, 241, 232, 222, 210, 196, 181, 165, 147,
    128, 108, 88, 66, 44, 22, 0, -22, -44, -66, -88, -108,
    -128, -147, -165, -181, -196, -210, -222, -232, -241, -247, -252, -255,
    -256, -255, -252, -247, -241, -232, -222, -210, -196, -181, -165, -147,
    -128, -108, -88, -66, -44, -22, 0, 22, 44, 66, 88, 108,
    128, 147, 165, 181, 196, 210, 222, 232, 241, 247, 252, 255,
};
static uint16_t blend565(uint16_t a, uint16_t b, uint32_t t)
{
    uint32_t r = ((a >> 11) * (256u - t) + (b >> 11) * t) >> 8;
    uint32_t g = (((a >> 5) & 63u) * (256u - t) + ((b >> 5) & 63u) * t) >> 8;
    uint32_t bl = ((a & 31u) * (256u - t) + (b & 31u) * t) >> 8;
    return (uint16_t)(r << 11 | g << 5 | bl);
}

static inline uint16_t cv_get(int32_t x, int32_t y)
{
    y += cv_oy;
    if ((uint32_t)x < cv_w && (uint32_t)y < cv_h)
        return swap16(cv_px[(uint32_t)y * cv_w + (uint32_t)x]);
    return C_PANEL;
}

/* an anti-aliased disc: coverage from the distance to the centre (pixel centres at +0.5, so in doubled units),
 * blended over what is there. r in pixels, ring: 0 = full disc, else only r - ring .. r */
static void cv_disc(int32_t cx, int32_t cy, int32_t r, int32_t ring, uint16_t c)
{
    int32_t x, y, ro2 = (2 * r + 1) * (2 * r + 1), ri2 = (2 * r - 1) * (2 * r - 1);
    int32_t in2 = ring ? (2 * (r - ring) + 1) * (2 * (r - ring) + 1) : -1, in1 = ring ? (2 * (r - ring) - 1) * (2 * (r - ring) - 1) : -1;
    for (y = cy - r - 1; y <= cy + r + 1; y++)
        for (x = cx - r - 1; x <= cx + r + 1; x++) {
            int32_t dx = 2 * (x - cx), dy = 2 * (y - cy), d2 = dx * dx + dy * dy, t;
            if (d2 >= ro2 || (ring && d2 < in1))
                continue;
            t = 256;
            if (d2 > ri2)                       /* the outer edge: 1 px of coverage */
                t = 256 * (ro2 - d2) / (ro2 - ri2);
            if (ring && d2 < in2)               /* the inner edge */
                t = 256 * (d2 - in1) / (in2 - in1);
            cv_pset(x, y, t >= 256 ? c : blend565(cv_get(x, y), c, (uint32_t)t));
        }
}

/* a line of width 2, for the arcs and pointers */
static void cv_line2(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    cv_line(x0, y0, x1, y1, c);
    cv_line(x0 + 1, y0, x1 + 1, y1, c);
    cv_line(x0, y0 + 1, x1, y1 + 1, c);
}

/* the knob's angle: value 0 at 225 deg (lower left), max at -45 deg (lower right), 270 deg of travel */
static void knob_xy(int32_t cx, int32_t cy, int32_t rad, int32_t deg, int32_t *x, int32_t *y)
{
    int32_t i;
    while (deg < 0) deg += 360;
    while (deg >= 360) deg -= 360;
    i = deg / 5;
    *x = cx + ((rad * COS_Q8[i]) >> 8);
    *y = cy - ((rad * COS_Q8[(i + 54u) % 72u]) >> 8);   /* sin = cos(deg - 90): 90 deg = 18 steps back = 54 on */
}

static void cv_arc(int32_t cx, int32_t cy, int32_t rad, int32_t deg0, int32_t deg1, uint16_t c)   /* clockwise on screen */
{
    int32_t d, x0, y0, x1, y1;
    knob_xy(cx, cy, rad, deg0, &x0, &y0);
    for (d = deg0 - 5; d >= deg1; d -= 5) {
        knob_xy(cx, cy, rad, d, &x1, &y1);
        cv_line2(x0, y0, x1, y1, c);
        x0 = x1; y0 = y1;
    }
}


static void fmt_u(char *s, uint32_t v)          /* decimal, no leading zeros */
{
    char b[12];
    uint32_t i = 0, j = 0;
    do { b[i++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (i) s[j++] = b[--i];
    s[j] = 0;
}
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void scat(char *d, const char *s) { d += slen(d); while ((*d++ = *s++)) ; }

static void fmt_s(char *s, int32_t v)          /* signed: +3, -12, 0 */
{
    s[0] = 0;
    if (v) scat(s, v < 0 ? "-" : "+");
    fmt_u(s + slen(s), (uint32_t)(v < 0 ? -v : v));
}

static void fmt_note(char *s, uint32_t n)       /* C4, F#3 */
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    s[0] = 0;
    scat(s, NN[n % 12u]);
    if (n < 12u) scat(s, "-");
    fmt_u(s + slen(s), n < 12u ? 1u : n / 12u - 1u);
}

static void zm_text(int x,int y,const char*s,unsigned size,uint16_t color){
 const felucca_font_t*f=size>=32?&FONT_L:&FONT_S;
 for(;*s;s++){
  unsigned gi=glyph(f,(uint8_t)*s),w=f->bw[gi],bpr=(w+1)/2;const uint8_t*p=f->data+f->off[gi]/4u;
  unsigned width=(w*size+f->h-1u)/f->h;
  for(unsigned yy=0;yy<size;yy++){
   int dy=y+(int)yy;if((unsigned)(dy+cv_oy)>=cv_h)continue;unsigned sy=yy*f->h/size;
   for(unsigned xx=0;xx<width;xx++){int dx=x+(int)xx-(int)(f->pad*size/f->h);if((unsigned)dx>=cv_w)continue;
    unsigned sx=xx*f->h/size,a=amber_font_byte(p,sy*bpr+sx/2u);a=sx&1?a&15:a>>4;
    if(a)cv_pset(dx,dy,a==15?color:blend565(cv_get(dx,dy),color,a*256u/15u));
   }
  }
  x+=(int)(f->adv[gi]*size/f->h);
 }
}
static unsigned zm_width(const char*s,unsigned size){return text_w(size>=32?&FONT_L:&FONT_S,s)*size/(size>=32?32u:16u);}
static void zm_center(int x,int y,const char*s,unsigned size,uint16_t c){zm_text(x-(int)zm_width(s,size)/2,y,s,size,c);}

static struct {
    uint32_t since, ready, rest_high, candidate, down, blocked;
} smk_pedal;

static void smk_sustain_poll(void)
{
    unsigned raw = fm1_in.pedal, high;
    if (fm1_in.frames < 16u) return; /* wait for completed ADC scans */
    if (!smk_pedal.ready) {
        high = raw >= 512u;
        if (!smk_pedal.since || high != smk_pedal.rest_high) {
            smk_pedal.rest_high = high; smk_pedal.since = fm1_ms + 1u;
        }
        if (fm1_ms + 1u - smk_pedal.since >= 100u) smk_pedal.ready = 1;
        return;
    }
    high = smk_pedal.rest_high ? raw < 256u : raw > 768u;
    if (smk_pedal.down) high = smk_pedal.rest_high ? raw < 768u : raw > 256u;
    if (high != smk_pedal.candidate) { smk_pedal.candidate = high; smk_pedal.since = fm1_ms; }
    if (fm1_ms - smk_pedal.since < 12u) return;
    if (smk_pedal.blocked) {
        if (!high) smk_pedal.blocked = 0;
        return; /* panic: must release before sustain can hold notes again */
    }
    if (high == smk_pedal.down) return;
    smk_pedal.down = high; mm_pedal_event(high);
}
