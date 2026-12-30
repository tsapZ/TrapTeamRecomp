// speaker_codec_hook.cpp - the portal's speaker: no sound packed without a set-up packer
//
// What Trap Team plays through the speaker of the Traptanium Portal (a trapped villain's voice) it packs itself, on a
// thread of its own (sub_821FC620), with the ADPCM of the G.726 standard: sub_821FBC20 packs one sample. Its state (r3)
// has the bits a sample gets at +4, 2 to 5, and picks four tables by them (0x820F3988, 0x820F39D0, 0x820F3A1C and the
// one of sub_821FB898). A player's game closed there after 28 minutes in Secret Sewers of Supreme Stink
// (0.12.0-beta.4, 2026-12-28): with bits that are none of these the table's place is empty, and it read address 0. How
// the state got there isn't known, it happened once in all reports so far.
//
// So a sample whose state has other bits isn't packed: its code is 0, which is silence. Safe: the caller
// (sub_821FBF48) only puts the code into the bits going to the speaker, and the state isn't touched.
#include <cstdint>

#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

bool SpeakerCodecHook(PPCRegister& state) {
  const uint8_t* base = rex::system::kernel_state()->memory()->virtual_membase();
  const uint32_t bits = rex::memory::load_and_swap<uint32_t>(base + state.u32 + 4);
  if (bits >= 2 && bits <= 5) return false;
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_WARN("Portal speaker: a sound's packer isn't set up ({} bits a sample), it stays silent", bits);
  }
  state.u64 = 0;
  return true;
}
