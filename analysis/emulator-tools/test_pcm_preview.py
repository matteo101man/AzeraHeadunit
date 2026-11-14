"""Compile and exercise the production bounded PCM parser; no CERF run."""
from pathlib import Path
import subprocess,tempfile,json
root=Path(__file__).resolve().parent
header=(root/'cerf-source/cerf/socs/omap3530/azera_pcm_preview.h').as_posix()
source=r'''
#define CERF_AZERA_PCM_PARSER_ONLY
#include "HEADER"
#include <cassert>
#include <vector>
#include <fstream>
#include <iterator>
#include <iostream>
void put(std::vector<uint8_t>& v,size_t n,uint32_t x){for(int i=0;i<4;i++)v[n+i]=uint8_t(x>>(i*8));}
int main(int argc,char**argv){
 std::vector<uint8_t> valid;
 for(int i=1;i<argc;i++){std::ifstream f(argv[i],std::ios::binary);std::vector<uint8_t> v((std::istreambuf_iterator<char>(f)),{});assert(AzeraValidatePreviewPcm(v.data(),v.size()));valid=v;}
 assert(argc==6 && valid.size()==1004);
 assert(!AzeraValidatePreviewPcm(nullptr,1004));
 for(size_t n=0;n<valid.size();n++)assert(!AzeraValidatePreviewPcm(valid.data(),n));
 for(size_t off:{0u,8u,12u,20u,22u,24u,28u,32u,34u,36u}){auto v=valid;v[off]^=0x80;assert(!AzeraValidatePreviewPcm(v.data(),v.size()));}
 for(size_t off:{4u,16u,40u}){auto v=valid;put(v,off,0xffffffff);assert(!AzeraValidatePreviewPcm(v.data(),v.size()));}
 auto v=valid;put(v,40,0);assert(!AzeraValidatePreviewPcm(v.data(),v.size()));
 v=valid;v.resize(8192,128);put(v,4,8184);put(v,40,8148);assert(AzeraValidatePreviewPcm(v.data(),v.size()));
 v.push_back(0);put(v,4,uint32_t(v.size()-8));put(v,40,uint32_t(v.size()-44));assert(!AzeraValidatePreviewPcm(v.data(),v.size()));
 v=valid;v.resize(48,0);put(v,4,40);put(v,40,3);assert(AzeraValidatePreviewPcm(v.data(),v.size()));
 v.resize(47);put(v,4,39);assert(!AzeraValidatePreviewPcm(v.data(),v.size()));
 v=valid;v.insert(v.end(),valid.begin()+12,valid.begin()+36);put(v,4,uint32_t(v.size()-8));assert(!AzeraValidatePreviewPcm(v.data(),v.size()));
 v=valid;v.insert(v.end(),valid.begin()+36,valid.end());put(v,4,uint32_t(v.size()-8));assert(!AzeraValidatePreviewPcm(v.data(),v.size()));
 std::cout<<"PASS: all five exact WAVs, 1004 truncations, RIFF/format/chunk corruptions, duplicate chunks, padding, null and 8192-byte bounds\n";
}
'''.replace('HEADER',header)
with tempfile.TemporaryDirectory(prefix='azera-pcm-parser-') as directory:
    d=Path(directory);(d/'pcm.cpp').write_text(source)
    vcvars=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat')
    (d/'build.bat').write_text(f'@echo off\ncall "{vcvars}" >nul\ncl /nologo /std:c++20 /EHsc /W4 pcm.cpp /Fe:pcm.exe\n')
    result=subprocess.run(['cmd','/c',str(d/'build.bat')],cwd=d,capture_output=True,text=True)
    if result.returncode:raise RuntimeError(result.stdout+result.stderr)
    paths=[root.parents[1]/'usb-sky-menu/audio-preview'/f'{name}.wav' for name in ['AM','FM','SAT','MEDIA','SETUP']]
    subprocess.run([str(d/'pcm.exe'),*[str(p) for p in paths]],check=True)
    report={'passed':True,'method':'Production C++ parser compiled with MSVC Win32; original exported app PCM files','cases':['all five original selection WAVs accepted','every truncated prefix rejected','invalid RIFF, WAVE, PCM, sample rate, channels and block alignment rejected','oversized/overflowing chunk and RIFF lengths rejected','duplicate fmt/data chunks rejected','empty audio and missing odd-chunk padding rejected','exact8192-byte upper bound accepted, larger buffer rejected']}
    (root/'azera-pcm-parser-validation.json').write_text(json.dumps(report,indent=2)+'\n')
