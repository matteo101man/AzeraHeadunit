"""Apply the exact Azera half/frame transfer model to the separate source copy."""
from pathlib import Path
import shutil,json
def patch(folder,BASE,inputs):
 def change(s,a,b):assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
 here=Path(__file__).parent;contract=here.parent/'build/audio-dma-contract-tests/validation.json';j=json.loads(contract.read_text());assert j['passed'] and j['halfBytes']==8320 and len(j['device1Cases'])==5;inputs.append(contract);inputs.extend([Path(__file__),here/'azera-audio-dma.h',here/'audio-dma-capture.cpp.inc']);shutil.copyfile(here/'azera-audio-dma.h',folder/'azera-audio-dma.h')
 header=folder/'omap3530_audio_player.h';s=header.read_text(encoding='utf-8');s=change(s,'#include <cstdint>','#include <cstdint>\n#include <cstdio>')
 s=change(s,'    void StartStream();','    void StartStream();\n    void OpenCapture();\n    void CloseCapture();\n    void CapturePCM(uint32_t,uint32_t,uint32_t,const uint8_t*,uint32_t,uint32_t);')
 s=change(s,'        bool                 in_flight = false;','        bool                 in_flight = false;\n        uint64_t generation=0;\n        bool half=false;\n        uint32_t next_source=0;')
 s=change(s,'    uint32_t element_bytes_ = 0;','    uint32_t element_bytes_ = 0;\n    uint32_t raw_page_bytes_=0,raw_page_count_=0;\n    bool azera_halves_=false,force_frame_only_=false;\n    uint64_t generation_=0;\n    std::mutex capture_mu_;\n    std::FILE* capture_=nullptr;\n    uint32_t capture_sequence_=0,trace_context_=0,trace_half_=0,trace_stack_=0;')
 header.write_text(s,encoding='utf-8')
 player=folder/'omap3530_audio_player.cpp';s=player.read_text(encoding='utf-8');s=change(s,'#include "azera-audio-clock.h"','#include "azera-audio-clock.h"\n#include "azera-audio-dma.h"\n#include "azera_pcm_preview.h"\n#include <algorithm>\n#include <cstdlib>')
 s=change(s,'void Omap3530AudioPlayer::OnReady() {','void Omap3530AudioPlayer::OnReady() {\n    OpenCapture();')
 s=change(s,'    sink_.Stop();','    sink_.Stop();\n    CloseCapture();')
 s=change(s,'      serial_tx_=enabled;','      if(serial_tx_!=enabled) ++generation_;\n      serial_tx_=enabled;')
 layout='''
      azera_halves_=AzeraAudioDmaHalf(nominal_pcm_hz_,raw_page_bytes_,raw_page_count_,element_bytes_)!=0;
      page_bytes_=azera_halves_?8320:raw_page_bytes_;
      page_count_=azera_halves_?2:raw_page_count_;
'''
 s=change(s,'      nominal_pcm_hz_=AzeraAudioPcmRate(regs,element_bytes_);','      nominal_pcm_hz_=AzeraAudioPcmRate(regs,element_bytes_);'+layout)
 s=change(s,'        page_bytes_ = s.elem_count * s.element_size;','        raw_page_bytes_ = s.elem_count * s.element_size;')
 s=change(s,'        page_count_ = s.frame_count;','        raw_page_count_ = s.frame_count;\n        ++generation_;')
 s=change(s,'element_bytes_=s.element_size; nominal_pcm_hz_=AzeraAudioPcmRate(serial_regs_,element_bytes_);','element_bytes_=s.element_size; nominal_pcm_hz_=AzeraAudioPcmRate(serial_regs_,element_bytes_);'+layout)
 s=change(s,'        active_ = false;','        active_ = false;\n        ++generation_;')
 s=change(s,'    uint32_t pages;','    uint32_t pages;bool halves;')
 s=change(s,'        pages = page_count_;','        pages = page_count_;halves=azera_halves_;')
 s=change(s,'const uint32_t prime = pages < static_cast<uint32_t>(kSlots)','const uint32_t prime = halves?1u:pages < static_cast<uint32_t>(kSlots)')
 s=change(s,'    uint32_t src, pb, pc, seq;','    uint32_t src, pb, pc, seq;bool halves;uint64_t generation;')
 s=change(s,'        ch  = channel_; seq = seq_++;','        ch  = channel_; seq = seq_++;halves=azera_halves_;generation=generation_;')
 s=change(s,'        emu_.Get<Omap3530Sdma>().SignalChannelFrame(ch, block, csac);','        if(!halves) emu_.Get<Omap3530Sdma>().SignalChannelFrame(ch, block, csac);\n        else CapturePCM(2,phys_page,seq,slot->bytes.data(),pb,page_pa);')
 s=change(s,'    slot->seq = seq;','    slot->seq = seq;slot->generation=generation;slot->half=halves;slot->next_source=csac;')
 start=s.index('void Omap3530AudioPlayer::OnPageDone(');end=s.index('uint32_t Omap3530AudioPlayer::SampleRateHz()',start)
 s=s[:start]+'''void Omap3530AudioPlayer::OnPageDone(WAVEHDR* hdr) {
    Slot* slot=nullptr;
    for(auto& candidate:slots_) if(&candidate.hdr==hdr) {slot=&candidate;break;}
    if(!slot || !slot->in_flight || !(hdr->dwFlags&WHDR_DONE)) return;
    sink_.Unprepare(&slot->hdr);slot->in_flight=false;
    bool active;int ch;
    { std::lock_guard<std::mutex> lk(mtx_);active=active_&&serial_tx_&&generation_==slot->generation;ch=channel_; }
    if(active && slot->half) {
        auto frozen=emu_.Get<EmulationFreeze>().WorkerSection();
        { std::lock_guard<std::mutex> lk(mtx_);active=active_&&serial_tx_&&generation_==slot->generation; }
        if(active) {
            const bool second=(slot->seq&1u)!=0;
            if(force_frame_only_) {
                emu_.Get<Omap3530Sdma>().SignalChannelFrame(ch,true,slot->next_source);
                CapturePCM(3,slot->seq&1u,8,nullptr,0,slot->next_source);
            } else if(emu_.Get<Omap3530Sdma>().SignalAzeraAudioHalf(ch,second,slot->next_source))
                CapturePCM(3,slot->seq&1u,second?8u:4u,nullptr,0,slot->next_source);
            else CapturePCM(4,slot->seq&1u,0,nullptr,0,slot->next_source);
        }
    }
    if(active) QueuePage();
}

'''+s[end:]
 s+= '\n'+(here/'audio-dma-capture.cpp.inc').read_text(encoding='utf-8');player.write_text(s,encoding='utf-8')
 sdma_h=BASE/'cerf/socs/omap3530/omap3530_sdma_base.h';sdma_cpp=BASE/'cerf/socs/omap3530/omap3530_sdma_base.cpp';inputs.extend([sdma_h,sdma_cpp]);s=sdma_h.read_text(encoding='utf-8');s=change(s,'    void SignalChannelFrame(int channel, bool block_boundary,','    bool SignalAzeraAudioHalf(int channel,bool second,uint32_t source);\n    void SignalChannelFrame(int channel, bool block_boundary,');(folder/sdma_h.name).write_text(s,encoding='utf-8')
 s=sdma_cpp.read_text(encoding='utf-8');s+='''
bool Omap3530SdmaBase::SignalAzeraAudioHalf(int channel,bool second,uint32_t source) {
    std::lock_guard<std::recursive_mutex> lk(state_mu_);
    if(channel<0 || channel>=static_cast<int>(channels_.size()) || !claimed_[channel]) return false;
    Channel& c=channels_[channel];
    if(!(c.ccr&kCcrEnable) || ExtractSyncSource(c.ccr)!=33u || c.cdsa!=0x49022008u || c.cen!=4160u || c.cfn!=1u || ElementSize(c.csdp)!=4u || c.cssa>0xffffffffu-16640u || source!=(second?c.cssa:c.cssa+8320u)) return false;
    c.csac=source;c.ccen=second?0u:2080u;c.ccfn=0;
    c.csr|=second?(kCsrFrame|kCsrBlock|kCsrLast):4u;
    UpdateIrqLines();return true;
}
''';(folder/sdma_cpp.name).write_text(s,encoding='utf-8')
 return [folder/sdma_h.name,folder/sdma_cpp.name,folder/'azera-audio-dma.h']
