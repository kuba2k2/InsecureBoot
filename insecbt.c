// Copyright (c) Kuba Szczodrzyński 2026-12-26.

#include <efi.h>
#include <efilib.h>

#define APP_DEBUG 0

#if APP_DEBUG
#define DebugPrint(...) Print(__VA_ARGS__)
#else
#define DebugPrint(...) (void)0
#endif

#define EFI_SECURITY_ARCH_PROTOCOL_GUID                  \
	{                                                    \
		0xA46423E3,                                      \
		0x4617,                                          \
		0x49f1,                                          \
		{0xB9, 0xFF, 0xD1, 0xBF, 0xA9, 0x11, 0x58, 0x39} \
}
#define EFI_SECURITY2_ARCH_PROTOCOL_GUID                 \
	{                                                    \
		0x94ab2f58,                                      \
		0x1438,                                          \
		0x4ef1,                                          \
		{0x91, 0x52, 0x18, 0x94, 0x1a, 0x3a, 0x0e, 0x68} \
	}

EFI_GUID gEfiSecurityArchProtocolGuid  = EFI_SECURITY_ARCH_PROTOCOL_GUID;
EFI_GUID gEfiSecurity2ArchProtocolGuid = EFI_SECURITY2_ARCH_PROTOCOL_GUID;

BOOLEAN PrintIfError(EFI_STATUS Status, CONST CHAR16 *fmt, ...) {
	if (!EFI_ERROR(Status))
		return FALSE;
	Print(L"Error: %r at: ", Status);
	va_list args;
	va_start(args, fmt);
	VPrint(fmt, args);
	va_end(args);
	Print(L"\r\n");
	return TRUE;
}

EFI_STATUS RebootToFwUi() {
	EFI_STATUS Status;
	UINT64 OsIndications = EFI_OS_INDICATIONS_BOOT_TO_FW_UI;

	Print(L"Rebooting to FW UI...\r\n");
	Status = gRT->SetVariable(
		L"OsIndications",
		&gEfiGlobalVariableGuid,
		EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS | EFI_VARIABLE_NON_VOLATILE,
		sizeof(UINT64),
		&OsIndications
	);
	if (PrintIfError(Status, L"SetVariable(OsIndications)"))
		return Status;

	Status = gRT->ResetSystem(EfiResetCold, EFI_SUCCESS, 0, NULL);
	if (PrintIfError(Status, L"ResetSystem()"))
		return Status;

	return Status;
}

EFI_STATUS ClearProtocolInterface(EFI_GUID *Protocol) {
	EFI_STATUS Status;
	EFI_HANDLE *Handles = NULL;
	UINTN HandleCount	= 0;

	Status = gBS->LocateHandleBuffer(
		/* SearchType= */ ByProtocol,
		/* Protocol= */ Protocol,
		/* SearchKey= */ NULL,
		/* NoHandles= */ &HandleCount,
		/* Buffer= */ &Handles
	);
	if (PrintIfError(Status, L"LocateHandleBuffer(%g)", Protocol))
		goto Exit;

	DebugPrint(L"Found %u handle(s) for %g\r\n", HandleCount, Protocol);

	for (UINTN i = 0; i < HandleCount; i++) {
		VOID *OldInterface;
		Status = gBS->HandleProtocol(Handles[i], Protocol, &OldInterface);
		if (PrintIfError(Status, L"HandleProtocol(Handles[%u])", i))
			goto Exit;

		Status = gBS->ReinstallProtocolInterface(
			/* Handle= */ Handles[i],
			/* Protocol= */ Protocol,
			/* OldInterface= */ OldInterface,
			/* NewInterface= */ NULL
		);
		if (PrintIfError(Status, L"ReinstallProtocolInterface(Handles[%u])", i))
			goto FreeHandles;
	}

FreeHandles:
	gBS->FreePool(Handles);
Exit:
	return Status;
}

EFI_STATUS efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
	EFI_STATUS Status = EFI_SUCCESS;
	InitializeLib(ImageHandle, SystemTable);

	EFI_INPUT_KEY Key;
	do {
		Status = gST->ConIn->ReadKeyStroke(gST->ConIn, &Key);
	} while (!EFI_ERROR(Status));

	Print(L"Press Vol+/Esc/Del/F10 to enter setup...\r\n");
	for (UINTN i = 0; i < 1000; i += 10) {
		gBS->Stall(10 * 1000);
		Status = gST->ConIn->ReadKeyStroke(gST->ConIn, &Key);
		if (EFI_ERROR(Status))
			continue;
		switch (Key.ScanCode) {
			case SCAN_UP:
			case SCAN_ESC:
			case SCAN_DELETE:
			case SCAN_F10:
				Status = RebootToFwUi();
				if (PrintIfError(Status, L"RebootToFwUi"))
					goto Exit;
				break;

			default:
				Print(L"Got key: %d %d\r\n", Key.ScanCode, Key.UnicodeChar);
				break;
		}
	}

	Status = ClearProtocolInterface(&gEfiSecurityArchProtocolGuid);
	if (PrintIfError(Status, L"ClearProtocolInterface(SecurityArch)"))
		goto Exit;
	Status = ClearProtocolInterface(&gEfiSecurity2ArchProtocolGuid);
	if (PrintIfError(Status, L"ClearProtocolInterface(Security2Arch)"))
		goto Exit;

Exit:
#if APP_DEBUG
	DebugPrint(L"Finished with status %r, press any key\r\n", Status);
	WaitForSingleEvent(ST->ConIn->WaitForKey, 0);
#endif

	Print(L"Exiting InsecureBoot...\r\n");

	return EFI_UNSUPPORTED;
}
