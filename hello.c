/* MiniOS EFI: hello-world + GOP + клавиатура в консоли UEFI */
#include <efi.h>
#include <efilib.h>


static EFI_GUID gop_guid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;

EFI_STATUS efi_main(EFI_HANDLE img, EFI_SYSTEM_TABLE *st) {
    InitializeLib(img, st);

    Print(L"=== MiniOS EFI hello ===\r\n");
    Print(L"Firmware %d.%d\r\n", st->Hdr.Revision >> 16, st->Hdr.Revision & 0xffff);

    /* GOP: инфо о фреймбуфере */
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = NULL;
    EFI_STATUS s = uefi_call_wrapper(BS->LocateProtocol, 3, &gop_guid, NULL, (void **)&gop);
    if (EFI_ERROR(s) || !gop) {
        Print(L"GOP: not found (%lx)\r\n", s);
    } else {
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *ci = gop->Mode->Info;
        Print(L"GOP mode %u: %ux%u pitch %u bpp %u\r\n",
              (UINT32)gop->Mode->Mode, ci->HorizontalResolution,
              ci->VerticalResolution, ci->PixelsPerScanLine,
              ci->PixelFormat == PixelBltOnly ? 0 : 32);
        Print(L"GOP framebuffer: 0x%lx, size %lu\r\n",
              (UINT64)gop->Mode->FrameBufferBase, (UINT64)gop->Mode->FrameBufferSize);
        /* попробуем переключить на 1024x768x32, если есть */
        for (UINT32 m = 0; m < gop->Mode->MaxMode; m++) {
            EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *mi = NULL;
            UINTN sz = 0;
            s = uefi_call_wrapper(gop->QueryMode, 4, gop, m, &sz, &mi);
            if (EFI_ERROR(s) || !mi) continue;
            Print(L"  mode %u: %ux%u fmt %u\r\n", m, mi->HorizontalResolution,
                  mi->VerticalResolution, mi->PixelFormat);
            if (mi->HorizontalResolution == 1024 && mi->VerticalResolution == 768 &&
                mi->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) {
                s = uefi_call_wrapper(gop->SetMode, 2, gop, m);
                Print(L"  -> SetMode %u: %lx\r\n", m, s);
                if (!EFI_ERROR(s))
                    Print(L"  now: 0x%lx %ux%u pitch %u\r\n",
                          (UINT64)gop->Mode->FrameBufferBase,
                          gop->Mode->Info->HorizontalResolution,
                          gop->Mode->Info->VerticalResolution,
                          gop->Mode->Info->PixelsPerScanLine);
            }
            FreePool(mi);
        }
    }

    Print(L"Press keys (ESC to exit)\r\n");
    for (;;) {
        EFI_INPUT_KEY k;
        UINTN idx;
        s = uefi_call_wrapper(BS->WaitForEvent, 3, 1, &ST->ConIn->WaitForKey, &idx);
        s = uefi_call_wrapper(ST->ConIn->ReadKeyStroke, 2, ST->ConIn, &k);
        if (EFI_ERROR(s)) continue;
        Print(L"key: uni=0x%04x scan=0x%04x\r\n", k.UnicodeChar, k.ScanCode);
        if (k.UnicodeChar == 0x1b) break;
    }
    Print(L"bye\r\n");
    return EFI_SUCCESS;
}
