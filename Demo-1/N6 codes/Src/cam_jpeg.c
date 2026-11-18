#include "cam_jpeg.h"
#include "tjpgd.h"
#include <string.h>

/* Workspace for TJpgDec (needs about 3.5 KB plus MCU buffers; 10 KB is plenty). */
#define CJ_WORK_SZ 10240
static uint8_t cj_work[CJ_WORK_SZ] __attribute__((aligned(4)));

typedef struct {
  const uint8_t *src;
  uint32_t len, pos;
  uint8_t *dst;
  int dw, dh, offx, offy;
} cj_ctx_t;

static size_t cj_in(JDEC *jd, uint8_t *buf, size_t n)
{
  cj_ctx_t *c = (cj_ctx_t *)jd->device;
  uint32_t rem = c->len - c->pos;
  if (n > rem) n = rem;
  if (buf) memcpy(buf, c->src + c->pos, n);   /* buf == NULL means "skip n bytes" */
  c->pos += (uint32_t)n;
  return n;
}

static int cj_out(JDEC *jd, void *bitmap, JRECT *rect)
{
  cj_ctx_t *c = (cj_ctx_t *)jd->device;
  const uint8_t *s = (const uint8_t *)bitmap;
  int w = rect->right - rect->left + 1;
  for (int y = rect->top; y <= rect->bottom; y++)
  {
    uint8_t *d = c->dst + ((size_t)(y + c->offy) * c->dw + (rect->left + c->offx)) * 3;
    memcpy(d, s, (size_t)w * 3);
    s += (size_t)w * 3;
  }
  return 1;   /* continue */
}

int cam_jpeg_to_letterbox(const uint8_t *jpg, uint32_t len,
                          uint8_t *dst, int dw, int dh, uint8_t pad,
                          int *src_w, int *src_h, int *off_x, int *off_y)
{
  JDEC jd;
  cj_ctx_t c = { jpg, len, 0, dst, dw, dh, 0, 0 };

  JRESULT r = jd_prepare(&jd, cj_in, cj_work, CJ_WORK_SZ, &c);
  if (r != JDR_OK) return 100 + (int)r;                 /* 100+: header or memory problem */
  if (jd.width > dw || jd.height > dh) return 200;      /* JPEG bigger than the model input */

  c.offx = (dw - jd.width) / 2;
  c.offy = (dh - jd.height) / 2;
  memset(dst, pad, (size_t)dw * dh * 3);

  r = jd_decomp(&jd, cj_out, 0);
  if (r != JDR_OK) return 300 + (int)r;                 /* 300+: decode problem */

  if (src_w) *src_w = jd.width;
  if (src_h) *src_h = jd.height;
  if (off_x) *off_x = c.offx;
  if (off_y) *off_y = c.offy;
  return 0;
}
