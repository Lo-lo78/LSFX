include("${CMAKE_CURRENT_LIST_DIR}/../Tools/ApplyFluidVoiceFilter.cmake")
function(lsfx_patch_sfizz_voice root header)
  set(dir "${root}/src/sfizz")
  file(COPY "${header}" DESTINATION "${dir}")
  file(READ "${dir}/Voice.cpp" v)
  if(v MATCHES "lsfx_sfizz_set_voice_filter_context")
    return()
  endif()
  file(READ "${dir}/FilterPool.h" h)
  lsfx_voice_replace(h [=[private:]=] [=[    float lsfxBaseCutoff() const noexcept { return baseCutoff; }
    float lsfxBaseResonance() const noexcept { return baseResonance; }
    ModMatrix::TargetId lsfxCutoffTarget() const noexcept { return cutoffTarget; }
    ModMatrix::TargetId lsfxResonanceTarget() const noexcept { return resonanceTarget; }
private:]=])
  file(WRITE "${dir}/FilterPool.h" "${h}")
  lsfx_voice_replace(v [=[#include "Voice.h"]=] [=[#include "Voice.h"
#include "LSFXVoiceLowPass.h"
static thread_local const lsfx_voice_lp_config* lsfx_sfizz_context = nullptr;
extern "C" void lsfx_sfizz_set_voice_filter_context(const void* p)
{ lsfx_sfizz_context = static_cast<const lsfx_voice_lp_config*>(p); }]=])
  lsfx_voice_replace(v [=[    std::vector<FilterHolder> filters_;]=] [=[    std::vector<FilterHolder> filters_;
    lsfx_voice_lp_state lsfxState_ {};
    unsigned lsfxMapped_ = 0;
    bool lsfxFilter(AudioSpan<float> buffer, bool stereo) noexcept;]=])
  lsfx_voice_replace(v [=[    impl.resetCrossfades();]=] [=[    impl.resetCrossfades();
    impl.lsfxState_ = {};
    impl.lsfxMapped_ = 0;
    if(region.ccModDepth(74, ModId::FilCutoff, 0).has_value()) impl.lsfxMapped_ |= 1;
    if(region.ccModDepth(71, ModId::FilResonance, 0).has_value()) impl.lsfxMapped_ |= 2;]=])
  lsfx_voice_replace(v [=[void Voice::Impl::filterStageMono(AudioSpan<float> buffer) noexcept]=] [=[bool Voice::Impl::lsfxFilter(AudioSpan<float> buffer, bool stereo) noexcept
{
    const auto* c = lsfx_sfizz_context;
    if(!c || !c->mode) {
        if(lsfxState_.mode) {
            lsfxState_ = {};
            for(unsigned i=0;i<region_->filters.size();++i) filters_[i].reset();
        }
        return false;
    }
    const bool hasFilter = !region_->filters.empty();
    const double base = hasFilter ? filters_[0].lsfxBaseCutoff() : lsfx_voice_lp::referenceMaximum(c->rate);
    const double baseRes = hasFilter ? filters_[0].lsfxBaseResonance() : 0.;
    auto& mm = resources_.getModMatrix();
    const float* cutoffMod = hasFilter ? mm.getModulation(filters_[0].lsfxCutoffTarget()) : nullptr;
    const float* resMod = hasFilter ? mm.getModulation(filters_[0].lsfxResonanceTarget()) : nullptr;
    const unsigned n = buffer.getNumFrames();
    float* l = buffer.getSpan(0).data();
    float* r = stereo ? buffer.getSpan(1).data() : nullptr;
    for(unsigned i=0;i<n;) {
        const unsigned k = (cutoffMod || resMod) && n-i>16 ? 16 : n-i;
        const unsigned last = i+k-1;
        const double hz = base * (cutoffMod ? lsfx_voice_lp::cents(cutoffMod[last]) : 1.);
        const double db = baseRes + (resMod ? resMod[last] : 0.);
        const double q = .70710678 * std::exp2(lsfx_voice_lp::clamp(db,-60.,60.)/6.020599913);
        lsfx_voice_lp::target(lsfxState_,c->mode,c->rate,lsfx_voice_lp::cutoff(*c,hz,(lsfxMapped_&1)!=0),lsfx_voice_lp::resonance(*c,q,(lsfxMapped_&2)!=0));
        lsfx_voice_lp::process(lsfxState_,l+i,r?r+i:nullptr,k);
        i+=k;
    }
    return true;
}
void Voice::Impl::filterStageMono(AudioSpan<float> buffer) noexcept]=])
  lsfx_voice_replace(v [=[    for (unsigned i = 0; i < region_->filters.size(); ++i) {
        filters_[i].process(inputChannel, outputChannel, numSamples);]=] [=[    if (!lsfxFilter(buffer, false)) for (unsigned i = 0; i < region_->filters.size(); ++i) {
        filters_[i].process(inputChannel, outputChannel, numSamples);]=])
  lsfx_voice_replace(v [=[    for (unsigned i = 0; i < region_->filters.size(); ++i) {
        filters_[i].process(inputChannels, outputChannels, numSamples);]=] [=[    if (!lsfxFilter(buffer, true)) for (unsigned i = 0; i < region_->filters.size(); ++i) {
        filters_[i].process(inputChannels, outputChannels, numSamples);]=])
  file(WRITE "${dir}/Voice.cpp" "${v}")
  message(STATUS "LSFX: installed sfizz voice-level LP replacement")
endfunction()
