/* MiniOS EFI: мышь через UEFI Simple Pointer Protocol.
 * В QEMU нужен -device virtio-mouse-pci: у OVMF нет рабочего PS/2 mouse драйвера,
 * а VirtioInputDxe даёт относительно 8192 ед. на пиксель.
 * На реальном железе (PS/2/USB) значения приходят в «пикселях» (скан-коды) —
 * различаем по кратности 8192.
 */
#include <efi.h>
#include <efilib.h>
#include <efipoint.h>
#include "mouse.h"
#include "graphics.h"

mouse_t mouse;

static EFI_SIMPLE_POINTER_PROTOCOL *sp = NULL;
#define VIRTIO_DIV 8192

int mouse_init(void) {
    EFI_GUID guid = EFI_SIMPLE_POINTER_PROTOCOL_GUID;
    EFI_STATUS s = uefi_call_wrapper(BS->LocateProtocol, 3, &guid, NULL, (void **)&sp);

    mouse.x = gfx.width / 2;
    mouse.y = gfx.height / 2;
    mouse.left = mouse.right = mouse.middle = 0;

    if (EFI_ERROR(s) || !sp) { sp = NULL; return -1; }
    uefi_call_wrapper(sp->Reset, 2, sp, FALSE);
    return 0;
}

static int norm(int v) {
    if (v == 0) return 0;
    if (v % VIRTIO_DIV == 0) return v / VIRTIO_DIV;
    return v;
}

int mouse_poll(void) {
    if (!sp) return 0;

    EFI_SIMPLE_POINTER_STATE st;
    EFI_STATUS s = uefi_call_wrapper(sp->GetState, 2, sp, &st);
    if (EFI_ERROR(s)) return 0;

    int dx = norm((int)st.RelativeMovementX);
    int dy = norm((int)st.RelativeMovementY);

    if (dx || dy) {
        mouse.dx = dx;
        mouse.dy = dy;
        mouse.x += dx;
        mouse.y += dy;
        if (mouse.x < 0) mouse.x = 0;
        if (mouse.y < 0) mouse.y = 0;
        if (mouse.x >= (int)gfx.width)  mouse.x = gfx.width - 1;
        if (mouse.y >= (int)gfx.height) mouse.y = gfx.height - 1;
    }

    int nl = st.LeftButton ? 1 : 0;
    if (nl && !mouse.left) mouse.left_clicked = 1;
    if (!nl && mouse.left) mouse.left_released = 1;
    mouse.left = nl;
    mouse.right = st.RightButton ? 1 : 0;
    return 1;
}
