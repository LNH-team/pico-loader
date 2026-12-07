#pragma once
#include "../Patch.h"

/// @brief Arm7 patch to disable the Slot-1 card IRQ (IREQ_MC) wake-up trigger in PM_GoSleepMode.
/// Prevents retail games from repeatedly waking from sleep mode when Slot-1 is empty.
class DisableCardIrqSleepPatch : public Patch
{
public:
    bool FindPatchTarget(PatchContext& patchContext) override;
    void ApplyPatch(PatchContext& patchContext) override;

private:
    u32* _patchTargetArm = nullptr;
    u16* _patchTargetThumb = nullptr;
};
