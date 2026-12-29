/* MiniOS EFI: клавиатура через UEFI ConIn (неблокирующий опрос) */
#include <efi.h>
#include <efilib.h>
#include "keyboard.h"

void keyboard_init(void) {
    uefi_call_wrapper(ST->ConIn->Reset, 2, ST->ConIn, FALSE);
}

char keyboard_poll(void) {
    EFI_INPUT_KEY k;
    EFI_STATUS s = uefi_call_wrapper(ST->ConIn->ReadKeyStroke, 2, ST->ConIn, &k);
    if (EFI_ERROR(s)) return 0;

    if (k.ScanCode == 0x17) return 27;          /* ESC */
    if (k.ScanCode == 0x08) return '\b';        /* backspace (scan-вариант) */

    if (k.UnicodeChar == 0) return 0;
    if (k.UnicodeChar == '\r') return '\n';
    if (k.UnicodeChar == 0x08) return '\b';
    if (k.UnicodeChar == 0x09) return '\t';
    if (k.UnicodeChar > 0x7E) return 0;
    return (char)(k.UnicodeChar & 0xFF);
}
