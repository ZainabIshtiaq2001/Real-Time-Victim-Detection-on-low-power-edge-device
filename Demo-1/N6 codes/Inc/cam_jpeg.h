#ifndef CAM_JPEG_H
#define CAM_JPEG_H
#include <stdint.h>

/* Decode a baseline JPEG and place it, centred, in an RGB888 buffer of size dw x dh,
 * filling the border with `pad` (114 = the grey the model was trained with).
 * No scaling: the JPEG must be no bigger than dw x dh.
 * Returns 0 on success, otherwise a non-zero code (see cam_jpeg.c).
 * Outputs the JPEG size and the offset where it was placed. */
int cam_jpeg_to_letterbox(const uint8_t *jpg, uint32_t len,
                          uint8_t *dst, int dw, int dh, uint8_t pad,
                          int *src_w, int *src_h, int *off_x, int *off_y);

#endif
