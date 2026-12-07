#include "common.h"
#include "../PatchContext.h"
#include "sharedMemory.h"
#include "ndsHeader.h"
#include "DisableCardIrqSleepPatch.h"

bool DisableCardIrqSleepPatch::FindPatchTarget(PatchContext& patchContext)
{
    auto romHeader = (const nds_header_ntr_t*)TWL_SHARED_MEMORY->ntrSharedMem.romHeader;
    u32 arm7Start = romHeader->arm7LoadAddress;
    u32 arm7Size = romHeader->arm7Size;
    u32 arm7End = arm7Start + arm7Size;

    _patchTargetArm = nullptr;
    _patchTargetThumb = nullptr;

    // ARM pattern in PM_GoSleepMode:
    //   beq +0xC             (0x0A000001)
    //   mov r0, #0x00100000  (0xE3A00601) ; OS_IE_CARD_LINE (IREQ_MC)
    //   bl  OS_EnableIrqMask (0xEB??????)
    if (arm7Size >= 12)
    {
        u32* start = (u32*)arm7Start;
        u32* end = (u32*)(arm7Start + (arm7Size & ~3u) - 8);
        for (u32* ptr = start; ptr < end; ptr++)
        {
            if (ptr[0] == 0x0A000001u &&
                ptr[1] == 0xE3A00601u &&
                (ptr[2] & 0xFF000000u) == 0xEB000000u)
            {
                _patchTargetArm = ptr;
                LOG_DEBUG("ARM7 sleep card irq enable (ARM) found at 0x%p\n", ptr);
                return true;
            }
        }
    }

    // Thumb patterns in PM_GoSleepMode:
    //   beq  +8               (0xD002)
    //   lsls r0, r0, #17      (0x0440)  OR  ldr r0, [pc, #imm] (0x48?? -> 0x00100000)
    //   bl   OS_EnableIrqMask (0xF??? 0xF???)
    if (arm7Size >= 8)
    {
        u16* start = (u16*)arm7Start;
        u16* end = (u16*)(arm7Start + (arm7Size & ~1u) - 6);
        for (u16* ptr = start; ptr < end; ptr++)
        {
            if (ptr[0] != 0xD002u)
                continue;

            if ((ptr[2] & 0xF800u) != 0xF000u || (ptr[3] & 0xF800u) != 0xF800u)
                continue;

            if (ptr[1] == 0x0440u)
            {
                _patchTargetThumb = ptr;
                LOG_DEBUG("ARM7 sleep card irq enable (Thumb shift) found at 0x%p\n", ptr);
                return true;
            }

            if ((ptr[1] & 0xFF00u) == 0x4800u)
            {
                u32 ldrAddr = (u32)&ptr[1];
                u32 poolAddr = ((ldrAddr + 4u) & ~3u) + ((u32)(ptr[1] & 0xFFu) << 2);
                if (poolAddr >= arm7Start && poolAddr + 4u <= arm7End &&
                    *(const u32*)poolAddr == 0x00100000u)
                {
                    _patchTargetThumb = ptr;
                    LOG_DEBUG("ARM7 sleep card irq enable (Thumb pool) found at 0x%p\n", ptr);
                    return true;
                }
            }
        }
    }

    LOG_WARNING("ARM7 sleep card irq enable not found\n");
    return true;
}

void DisableCardIrqSleepPatch::ApplyPatch(PatchContext& patchContext)
{
    if (_patchTargetArm)
    {
        // Replace `beq +0xC` with unconditional `b +0xC` to skip enabling IREQ_MC.
        *_patchTargetArm = 0xEA000001u;
    }
    else if (_patchTargetThumb)
    {
        // Replace `beq +8` with unconditional `b +8` to skip enabling IREQ_MC.
        *_patchTargetThumb = 0xE002u;
    }
}
