/* MiniOS EFI: графика через GOP (UEFI Graphics Output Protocol) */
#include <efi.h>
#include <efilib.h>
#include "graphics.h"
#include "font8x8.h"

gfx_t gfx;

/* выбираем режим: предпочитаем 1024x768 BGRX, иначе текущий */
int gfx_init(void) {
    static EFI_GUID gop_guid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    EFI_STATUS s;

    s = uefi_call_wrapper(BS->LocateProtocol, 3, &gop_guid, NULL, (void **)&gop);
    if (EFI_ERROR(s) || !gop) return -1;

    int best = -1;
    for (UINT32 m = 0; m < gop->Mode->MaxMode; m++) {
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *mi = NULL;
        UINTN sz = 0;
        s = uefi_call_wrapper(gop->QueryMode, 4, gop, m, &sz, &mi);
        if (EFI_ERROR(s) || !mi) continue;
        if (mi->HorizontalResolution == 1024 && mi->VerticalResolution == 768 &&
            mi->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) {
            best = (int)m;
            FreePool(mi);
            break;
        }
        FreePool(mi);
    }
    if (best >= 0) {
        s = uefi_call_wrapper(gop->SetMode, 2, gop, (UINT32)best);
        if (EFI_ERROR(s)) best = -1;
    }

    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *ci = gop->Mode->Info;
    gfx.width = ci->HorizontalResolution;
    gfx.height = ci->VerticalResolution;
    gfx.pitch = gfx.width;
    gfx.front_pitch = ci->PixelsPerScanLine * 4;
    gfx.front = (uint8_t *)(UINTN)gop->Mode->FrameBufferBase;
    gfx.bpp = 32;
    gfx.direct = (ci->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) ? 1 : 0;

    VOID *buf = NULL;
    s = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData,
                          (UINTN)gfx.width * gfx.height * 4, &buf);
    if (EFI_ERROR(s) || !buf) return -1;
    gfx.fb = (uint32_t *)buf;

    gfx_reset_clip();

    /* заливаем чёрным, чтобы не показывать мусор со скриншота шелла */
    gfx_fillrect(0, 0, gfx.width, gfx.height, 0);
    return 0;
}

static uint32_t pack_channel(uint32_t value, uint8_t size, uint8_t pos) {
    if (!size || size > 8) return 0;
    uint32_t max = (1u << size) - 1;
    return (((value * max + 127) / 255) << pos);
}

void gfx_set_clip(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x > (int)gfx.width) x = gfx.width;
    if (y > (int)gfx.height) y = gfx.height;
    if (x + w > (int)gfx.width) w = gfx.width - x;
    if (y + h > (int)gfx.height) h = gfx.height - y;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    gfx.clip_x = x; gfx.clip_y = y;
    gfx.clip_w = w; gfx.clip_h = h;
}

void gfx_reset_clip(void) {
    gfx.clip_x = 0; gfx.clip_y = 0;
    gfx.clip_w = gfx.width; gfx.clip_h = gfx.height;
}

void gfx_blit_rect(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > (int)gfx.width) w = gfx.width - x;
    if (y + h > (int)gfx.height) h = gfx.height - y;
    if (w <= 0 || h <= 0) return;

    for (int j = 0; j < h; j++) {
        uint32_t *src = &gfx.fb[(y + j) * gfx.pitch + x];
        uint8_t *dst = gfx.front + (y + j) * gfx.front_pitch + x * 4;
        if (gfx.direct) {
            uint32_t *d32 = (uint32_t *)dst;
            for (int i = 0; i < w; i++) d32[i] = src[i] | 0xFF000000u;
        } else {
            /* BGRX -> RGBX (fallback для PixelRedGreenBlue...) */
            for (int i = 0; i < w; i++) {
                uint32_t c = src[i];
                uint32_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
                dst[i * 4 + 0] = (uint8_t)b;
                dst[i * 4 + 1] = (uint8_t)g;
                dst[i * 4 + 2] = (uint8_t)r;
                dst[i * 4 + 3] = 0xFF;
            }
        }
    }
}

void gfx_blit(void) { gfx_blit_rect(0, 0, gfx.width, gfx.height); }

void gfx_fillrect(int x, int y, int w, int h, uint32_t color) {
    int cx1 = gfx.clip_x + gfx.clip_w;
    int cy1 = gfx.clip_y + gfx.clip_h;
    if (x < gfx.clip_x) { w -= gfx.clip_x - x; x = gfx.clip_x; }
    if (y < gfx.clip_y) { h -= gfx.clip_y - y; y = gfx.clip_y; }
    if (x + w > cx1) w = cx1 - x;
    if (y + h > cy1) h = cy1 - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) {
        uint32_t *row = &gfx.fb[(y + j) * gfx.pitch + x];
        for (int i = 0; i < w; i++) row[i] = color;
    }
}

void gfx_rect(int x, int y, int w, int h, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    gfx_fillrect(x, y, w, 1, color);
    gfx_fillrect(x, y + h - 1, w, 1, color);
    gfx_fillrect(x, y, 1, h, color);
    gfx_fillrect(x + w - 1, y, 1, h, color);
}

void gfx_putchar(int x, int y, char c, uint32_t fg, uint32_t bg) {
    if (c < 32 || c > 126) return;
    const uint8_t *glyph = font8x8[(int)c - 32];
    for (int row = 0; row < 8; row++) {
        uint8_t bits = glyph[row];
        for (int col = 0; col < 8; col++) {
            uint32_t color = (bits & (0x80 >> col)) ? fg : bg;
            gfx_pixel(x + col, y + row, color);
        }
    }
}

void gfx_text(int x, int y, const char *s, uint32_t fg, uint32_t bg) {
    while (*s) {
        gfx_putchar(x, y, *s++, fg, bg);
        x += 8;
    }
}
