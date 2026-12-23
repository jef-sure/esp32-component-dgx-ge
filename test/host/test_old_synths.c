/*
 * A build with a Makefile of its own that chooses the synthesizers as it did up to 0.7, DGX_GE_SYNTH_<NAME>=1: only
 * FM_SYNTH_<NAME>=1 chooses them now, and a header of the old names says so. Compiled by run-old-names with the old
 * definition alone, which is an error, and with both, as dgx_ge_synths gives them. (FM alone is what a build that says none
 * has, so DGX_GE_SYNTH_FM=1 alone is right as it is.)
 */
#ifdef BY_MIXER
#include "dgx_ge_mixer.h"
#else
#include "dgx_ge_synth.h"
#endif

int game_synths[1 + DGX_GE_SYNTH_CHIP + DGX_GE_SYNTH_NES + DGX_GE_SYNTH_FM];
