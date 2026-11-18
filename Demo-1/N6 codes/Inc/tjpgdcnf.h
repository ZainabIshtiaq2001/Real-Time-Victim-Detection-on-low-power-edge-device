/*----------------------------------------------*/
/* TJpgDec System Configurations R0.03          */
/* Settings for the N6 project: RGB888 output.  */
/*----------------------------------------------*/

#define	JD_SZBUF		512
/* Size of the stream input buffer */

#define JD_FORMAT		0
/* Output pixel format: 0 = RGB888 (3 bytes per pixel, order R,G,B) */

#define	JD_USE_SCALE	0
/* Output descaling: off */

#define JD_TBLCLIP		1
/* Table conversion for saturation arithmetic (about 1 KB more code, slightly faster) */

#define JD_FASTDECODE	1
/* Optimization level 1: 32-bit barrel shifter, workspace about 3480 bytes plus MCU buffers */

#if JD_FASTDECODE == 0
 #define TJPGD_WORKSPACE_SIZE 3100
#elif JD_FASTDECODE == 1
 #define TJPGD_WORKSPACE_SIZE 3500
#elif JD_FASTDECODE == 2
 #define TJPGD_WORKSPACE_SIZE (3500 + 6144)
#endif
