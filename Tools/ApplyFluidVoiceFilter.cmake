# Strict anchored patch for the private FluidSynth 2.6.2/2.6.3 sources.
function(lsfx_voice_replace var needle replacement)
  string(FIND "${${var}}" "${needle}" pos)
  if(pos LESS 0)
    message(FATAL_ERROR "LSFX voice LP: missing anchor ${needle}")
  endif()
  string(LENGTH "${needle}" n)
  math(EXPR after "${pos}+${n}")
  string(SUBSTRING "${${var}}" ${after} -1 tail)
  string(FIND "${tail}" "${needle}" duplicate)
  if(NOT duplicate LESS 0)
    message(FATAL_ERROR "LSFX voice LP: ambiguous anchor ${needle}")
  endif()
  string(REPLACE "${needle}" "${replacement}" result "${${var}}")
  set(${var} "${result}" PARENT_SCOPE)
endfunction()
function(lsfx_apply_voice_filter root header)
  set(dir "${root}/src/rvoice")
  file(COPY "${header}" DESTINATION "${dir}")
  file(READ "${dir}/fluid_iir_filter.h" h)
  lsfx_voice_replace(h [=[#include "fluidsynth_priv.h"]=] [=[#include "fluidsynth_priv.h"
#include "LSFXVoiceLowPass.h"]=])
  lsfx_voice_replace(h [=[struct _fluid_iir_filter_t
{]=] [=[struct _fluid_iir_filter_t
{
    lsfx_voice_lp_state lsfx_state;
    int lsfx_channel_plus_one, lsfx_mapped_cc;]=])
  lsfx_voice_replace(h [=[DECLARE_FLUID_RVOICE_FUNCTION(fluid_iir_filter_set_q);]=] [=[DECLARE_FLUID_RVOICE_FUNCTION(fluid_iir_filter_set_q);
DECLARE_FLUID_RVOICE_FUNCTION(lsfx_fluid_iir_set_channel);]=])
  file(WRITE "${dir}/fluid_iir_filter.h" "${h}")
  file(READ "${dir}/fluid_iir_filter.c" c)
  lsfx_voice_replace(c [=[    iir_filter->hist1 = 0;]=] [=[    memset(&iir_filter->lsfx_state, 0, sizeof(iir_filter->lsfx_state));
    iir_filter->lsfx_channel_plus_one = iir_filter->lsfx_mapped_cc = 0;
    iir_filter->hist1 = 0;]=])
  lsfx_voice_replace(c [=[#include "fluid_conv.h"]=] [=[#include "fluid_conv.h"
#include <string.h>]=])
  lsfx_voice_replace(c [=[    iir_filter->type = type;]=] [=[    memset(&iir_filter->lsfx_state, 0, sizeof(iir_filter->lsfx_state));
    iir_filter->lsfx_channel_plus_one = iir_filter->lsfx_mapped_cc = 0;
    iir_filter->type = type;]=])
  # The primary filter's channel event is queued at each note start. The custom filter remains zero-initialized.
  string(APPEND c [=[
DECLARE_FLUID_RVOICE_FUNCTION(lsfx_fluid_iir_set_channel)
{
    fluid_iir_filter_t *f = obj;
    f->lsfx_channel_plus_one = param[0].i + 1;
    f->lsfx_mapped_cc = param[1].i;
}
]=])
  file(WRITE "${dir}/fluid_iir_filter.c" "${c}")
  set(path "${root}/src/synth/fluid_voice.c")
  file(READ "${path}" v)
  lsfx_voice_replace(v [=[    for(n = 0; n < FLUID_N_ELEMENTS(list_of_generators_to_initialize); n++)]=] [=[    {
        int mapped = 0;
        for(i = 0; i < voice->mod_count; ++i)
        {
            const fluid_mod_t *m = &voice->mod[i];
            if(m->amount == 0) continue;
            if(m->dest == GEN_FILTERFC || m->dest == GEN_MODENVTOFILTERFC || m->dest == GEN_MODLFOTOFILTERFC)
            {
                if(((m->flags1 & FLUID_MOD_CC) && m->src1 == 74) || ((m->flags2 & FLUID_MOD_CC) && m->src2 == 74)) mapped |= 1;
            }
            if(m->dest == GEN_FILTERQ)
            {
                if(((m->flags1 & FLUID_MOD_CC) && m->src1 == 71) || ((m->flags2 & FLUID_MOD_CC) && m->src2 == 71)) mapped |= 2;
            }
        }
        UPDATE_RVOICE_GENERIC_I2(lsfx_fluid_iir_set_channel, &voice->rvoice->resonant_filter, voice->chan, mapped);
    }
    for(n = 0; n < FLUID_N_ELEMENTS(list_of_generators_to_initialize); n++)]=])
  file(WRITE "${path}" "${v}")
  set(path "${dir}/fluid_iir_filter_impl.cpp")
  file(READ "${path}" cpp)
  lsfx_voice_replace(cpp [=[#include <cmath>]=] [=[#include <cmath>
static thread_local const lsfx_voice_lp_config* lsfx_context = nullptr;
extern "C" FLUIDSYNTH_API void lsfx_fluid_set_voice_filter_context(const void* p)
{ lsfx_context = static_cast<const lsfx_voice_lp_config*>(p); }]=])
  lsfx_voice_replace(cpp [=[    // This is the last filter in the chain - the default SF2 filter that always runs. This one must apply the final envelope gain.]=] [=[    if(resonant_filter->lsfx_state.mode)
    {
        lsfx_voice_lp::process(resonant_filter->lsfx_state, dsp_buf, (fluid_real_t*)nullptr, count);
        auto amp = resonant_filter->amp;
        for(unsigned i=0;i<count;++i) { dsp_buf[i] *= amp; amp += resonant_filter->amp_incr; }
        resonant_filter->amp = amp;
        return;
    }
    // This is the last filter in the chain - the default SF2 filter that always runs. This one must apply the final envelope gain.]=])
  lsfx_voice_replace(cpp [=[    bool calc_coeff_flag = false;]=] [=[    const int ch = iir_filter->lsfx_channel_plus_one - 1;
    if(lsfx_context && ch >= 0 && ch < 16 && lsfx_context[ch].mode)
    {
        const auto& c = lsfx_context[ch];
        const auto q = iir_filter->last_q + (iir_filter->q_incr_count > 0 ? iir_filter->q_incr * iir_filter->q_incr_count : 0);
        const double hz = 8.1757989156 * lsfx_voice_lp::cents(iir_filter->fres + fres_mod);
        lsfx_voice_lp::target(iir_filter->lsfx_state,c.mode,c.rate,lsfx_voice_lp::cutoff(c,hz,(iir_filter->lsfx_mapped_cc&1)!=0),lsfx_voice_lp::resonance(c,q,(iir_filter->lsfx_mapped_cc&2)!=0));
        iir_filter->last_q=q; iir_filter->q_incr_count=0; iir_filter->fres_incr_count=0;
        return;
    }
    if(iir_filter->lsfx_state.mode)
    {
        iir_filter->lsfx_state={}; iir_filter->hist1=iir_filter->hist2=0;
        iir_filter->filter_startup=1;
    }
    bool calc_coeff_flag = false;]=])
  file(WRITE "${path}" "${cpp}")
  message(STATUS "LSFX: installed FluidSynth voice-level LP replacement")
endfunction()
