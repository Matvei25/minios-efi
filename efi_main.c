/* MiniOS EFI: графическая сессия. Запуск из EFI Shell: minios.efi
 * ESC или "Logout" — возврат в EFI Shell.
 */
#include <efi.h>
#include <efilib.h>
#include "graphics.h"
#include "keyboard.h"
#include "mouse.h"
#include "desktop.h"
#include "fs.h"

extern void apps_init(void);

EFI_STATUS efi_main(EFI_HANDLE img, EFI_SYSTEM_TABLE *st) {
    InitializeLib(img, st);

    if (fs_init((void *)img) < 0) {
        Print(L"MiniOS: no loaded image / filesystem\r\n");
        return EFI_SUCCESS;
    }

    if (gfx_init() != 0) {
        Print(L"MiniOS: GOP not found\r\n");
        return EFI_SUCCESS;
    }

    mouse_init();
    keyboard_init();

    desktop_init();
    desktop.user_name = "matvey";
    apps_init();

    desktop_step();          /* запомнить стартовую позицию курсора */
    desktop_render();

    while (desktop.running) {
        int had_input = 0;

        char key = keyboard_poll();
        if (key == 27) { desktop.running = 0; break; }   /* ESC -> EFI Shell */
        if (key) { desktop_key(key); had_input = 1; }

        while (mouse_poll()) had_input = 1;

        if (had_input || desktop.active_drag) {
            desktop_step();
            desktop_render();
        }
    }

    if (fs_is_dirty()) fs_save();

    /* вернуть чёрный экран и обновить консоль для шелла */
    uefi_call_wrapper(ST->ConOut->ClearScreen, 1, ST->ConOut);
    return EFI_SUCCESS;
}
