/*
 * The Software renderer (port/psycross/software.cpp): the launcher's Renderer
 * option. The CPU draws as the PlayStation's GPU does, into PsyCross's VRAM,
 * and the window shows that picture without OpenGL.
 */
#ifndef REWRAITHED_SOFTWARE_H
#define REWRAITHED_SOFTWARE_H

#ifdef __cplusplus
extern "C" {
#endif

extern int g_port_software;         /* set before PsyX_Initialise, then fixed */
extern int g_port_software_linear;  /* the "Scaling" setting: 1 bilinear */

/* A w x h picture of 8-bit R, G, B bytes for the next swap, in place of the
 * display area of VRAM (movies). `stride` is in bytes; w 0 shows black. */
void port_software_show_rgb(const unsigned char *rgb, int w, int h, int stride);

/* The window as the next swap shows it: 32-bit B, G, R, X, last row first, as
 * glReadPixels gives it. */
void port_software_read_window(unsigned char *bgrx, int w, int h);

/* a black window, at once (while the display changes its mode) */
void port_software_black(void);

/* The rest is called from PsyCross (port/fixups.cmake) and psyx_port.cpp. */
int port_software_create_window(const char *title, int fullscreen);
void port_software_swap_interval(int interval);
void port_software_begin(void);
void port_software_show_vram(int x, int y, int w, int h);
void port_software_swap(void);
void port_software_screenshot(void);
void port_software_fill(int x, int y, int w, int h, int r, int g, int b);
void port_software_moved(unsigned short *row, int w);
void port_software_keep_shown(int x, int y, int w, int h);
void port_software_draw(unsigned int *list, int single);

#ifdef __cplusplus
}
#endif

#endif
