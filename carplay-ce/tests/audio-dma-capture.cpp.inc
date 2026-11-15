/* Read-only synthetic-fixture instrumentation, disabled without explicit opt-in. */
void Omap3530AudioPlayer::CapturePCM(uint32_t type,uint32_t half,uint32_t aux,const uint8_t*data,uint32_t bytes,uint32_t address) {
    std::lock_guard<std::mutex> lk(capture_mu_);
    if(!capture_ || bytes>8320 || (bytes && !data)) return;
    const uint32_t h[]={0x41445043u,type,++capture_sequence_,half,aux,bytes,address,force_frame_only_?1u:0u};
    if(std::fwrite(h,sizeof h,1,capture_)!=1 || (bytes && std::fwrite(data,bytes,1,capture_)!=1)) {
        std::fclose(capture_); capture_=nullptr; return;
    }
    std::fflush(capture_);
}
void Omap3530AudioPlayer::OpenCapture() {
    char* value=nullptr;size_t count=0;
    _dupenv_s(&value,&count,"CERF_AZERA_AUDIO_CAPTURE");
    if(value && value[0]) capture_=(fopen_s(&capture_,value,"wb")==0?capture_:nullptr);
    std::free(value);
    if(!capture_) return;
    value=nullptr;count=0;_dupenv_s(&value,&count,"CERF_AZERA_AUDIO_FRAME_ONLY_CONTROL");
    force_frame_only_=value && std::strcmp(value,"1")==0;std::free(value);
    if(force_frame_only_) LOG(Caution,"[Azera-Audio-DMA] TEST NEGATIVE CONTROL: half interrupts suppressed\n");
    auto& traces=emu_.Get<TraceManager>();
    traces.OnPc(0xc0877f48u,[this](const TraceContext& c){
        trace_context_=0;
        if(AzeraPcmGuestWord(c,c.pc).value_or(0)!=0xe1a0c00du || c.regs[1]<2 || c.regs[1]>3) return;
        trace_context_=c.regs[0];trace_half_=c.regs[1];trace_stack_=c.regs[13];
    });
    traces.OnPc(0xc0877fb0u,[this](const TraceContext& c){
        if(!trace_context_ || c.regs[11]!=trace_stack_) return;
        const auto base=AzeraPcmGuestWord(c,trace_context_+0xb8u);
        const uint32_t half=trace_half_;trace_context_=0;
        if(!base || *base>0xffffffffu-(half+1u)*8320u || c.regs[4]>8320u) return;
        const uint32_t va=*base+half*8320u;
        std::vector<uint8_t> pcm(8320);
        for(uint32_t at=0;at<8320;) {
            const auto host=c.emu.Get<ArmJit>().ResolveGuestVaToHost(va+at);
            if(!host) return;
            const uint32_t n=(std::min)(8320u-at,4096u-((va+at)&4095u));
            std::memcpy(pcm.data()+at,host,n);at+=n;
        }
        CapturePCM(1,half-2,c.regs[4],pcm.data(),8320,va);
    });
}
void Omap3530AudioPlayer::CloseCapture() {
    std::lock_guard<std::mutex> lk(capture_mu_);
    if(capture_) std::fclose(capture_);
    capture_=nullptr;
}
