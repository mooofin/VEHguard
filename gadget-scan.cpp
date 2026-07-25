#include<Windows.h>
#include<cstdio>
#include "gadget-scan.h"

UINT64 GetNtdllBaseAddress()
{
	HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
	return (UINT64)hNtdll;
}

UINT64 FindRetGadget() {
	HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
	if (!hNtdll) return 0;
	PIMAGE_DOS_HEADER pDosHeader = (PIMAGE_DOS_HEADER)hNtdll;
	PIMAGE_NT_HEADERS pNt = (PIMAGE_NT_HEADERS)((BYTE*)hNtdll + pDosHeader->e_lfanew);
	PIMAGE_SECTION_HEADER pSec = IMAGE_FIRST_SECTION(pNt);
	/* it is a macro which expans to 
	(PIMAGE_SECTION_HEADER)((BYTE*)pNt + 4 + sizeof(IMAGE_FILE_HEADER) + pNt->FileHeader.SizeOfOptionalHeader)

	*/

    for (WORD i = 0; i < pNt->FileHeader.NumberOfSections; i++) {
        if (memcmp(pSec[i].Name, ".text", 5) == 0) {
            BYTE* base = (BYTE*)hNtdll + pSec[i].VirtualAddress;
            DWORD  size = pSec[i].Misc.VirtualSize;

            for (DWORD j = 0; j < size; j++) {
                if (base[j] == 0xC3) {
                    return (UINT64)(base + j);
                }
            }
        }
    }

    return 0;
}


