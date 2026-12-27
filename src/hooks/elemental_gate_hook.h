#pragma once

#include <cstdint>

#include <rex/ppc/context.h>

namespace trapteamrecomp::elemental_gate {

// Called at a script's "check value" op after its compare (NightmareCheckHook, 0x82285CE0) while skylanders::run::GatesOpen():
// `op` is the op, `r3` the result, below 1 for no.
void Check(uint8_t* base, uint32_t op, PPCRegister& r3);

}  // namespace trapteamrecomp::elemental_gate
