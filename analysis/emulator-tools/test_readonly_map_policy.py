"""Compile and exercise the production path resolver against host-only fixtures."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parent
source=(root/'cerf-source/cerf/peripherals/cerf_virt/folder_share_path.cpp').read_text()
method=source[source.index('uint16_t FolderSharePath::ToWin32Path'):source.index('uint32_t FolderSharePath::FiletimeToLong')]
prefix=r'''
#define NOMINMAX
#define CERF_AZERA_OAT
#define LOG(...) ((void)0)
#include <windows.h>
#include <string>
#include <cwchar>
#include <cstdint>
#include <cassert>
#include <iostream>
namespace CerfVirt {
constexpr uint16_t kMaxLfn=256, kErrorPathNotFound=3, kErrorInvalidName=123;
constexpr uint16_t kErrorWriteProtect=19,kErrorAccessDenied=5,kErrorNoError=0;
}
struct FolderShareConfig {
 std::wstring host, maps, primary;
 std::wstring HostRoot() const { return host; }
 std::wstring ReadOnlyMapRoot() const { return maps; }
 std::wstring ReadOnlyMapPrimary() const { return primary; }
};
struct FakeEmu {
 FolderShareConfig cfg;
 template<class T> T& Get() { return cfg; }
};
class FolderSharePath {
public:
 FakeEmu& emu_;
 FolderSharePath(FakeEmu& e):emu_(e){}
 uint16_t ToWin32Path(const uint16_t*,uint16_t,std::wstring&,bool=false) const;
};
'''
suffix=r'''
int wmain(int argc,wchar_t** argv) {
 assert(argc==3);
 FakeEmu e; e.cfg.host=argv[1]; e.cfg.maps=argv[2]; FolderSharePath p(e);
 std::wstring out;
 auto resolve=[&](const wchar_t* n,bool write=false) {
  return p.ToWin32Path(reinterpret_cast<const uint16_t*>(n),
    static_cast<uint16_t>(wcslen(n)*2),out,write);
 };
 assert(resolve(L"\\__maps_DiskA2\\MAP\\sample.bin")==0);
 assert(out==e.cfg.maps+L"\\MAP\\sample.bin");
 HANDLE h=CreateFileW(out.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
 assert(h!=INVALID_HANDLE_VALUE);
 char buf[4]; DWORD count=0;
 assert(ReadFile(h,buf,4,&count,nullptr) && count==4 && buf[0]=='m');
 assert(!WriteFile(h,"bad",3,&count,nullptr) && GetLastError()==ERROR_ACCESS_DENIED);
 assert(!SetEndOfFile(h) && GetLastError()==ERROR_ACCESS_DENIED);
 CloseHandle(h);
 for (const auto* n: {L"\\__maps_DiskA2",L"\\__maps_DiskA2\\new.bin",
      L"/../virtual/./__MAPS_DISKA2/MAP/sample.bin"})
  assert(resolve(n,true)==CerfVirt::kErrorWriteProtect);
 assert(resolve(L"\\..\\outside\\x",true)==CerfVirt::kErrorInvalidName);
 assert(resolve(L"\\__maps_DiskA2\\..\\local.txt",true)==0);
 assert(out==e.cfg.host+L"\\local.txt");
 assert(resolve(L"\\__maps_DiskA20\\local.txt",true)==0);
 assert(resolve(L"\\shortcut\\MAP\\sample.bin",true)==CerfVirt::kErrorAccessDenied);
 assert(resolve(L"\\shortcut\\MAP\\sample.bin")==CerfVirt::kErrorAccessDenied);
 e.cfg.primary=e.cfg.maps+L"\\MAP\\sample.bin";
 assert(resolve(L"\\__maps_DiskA2\\MAP\\MAPDATA\\NA_LE.hafp")==0);
 assert(out==e.cfg.primary);
 assert(resolve(L"\\__maps_DiskA2\\MAP\\MAPDATA\\NA_LE.hafp",true)==CerfVirt::kErrorWriteProtect);
 std::wcout << L"PASS: direct reads, host write/EOF rejection, alias mutation denial, normalized paths and traversal bounds\n";
}
'''
with tempfile.TemporaryDirectory(prefix='azera-map-policy-') as temporary:
 d=Path(temporary); host=d/'virtual'; maps=d/'maps'; host.mkdir(); (maps/'MAP').mkdir(parents=True)
 fixture=maps/'MAP/sample.bin'; fixture.write_bytes(b'maps')
 junction=host/'shortcut'
 subprocess.run(['cmd','/c','mklink','/J',str(junction),str(maps)],check=True,capture_output=True)
 (d/'policy.cpp').write_text(prefix+method+suffix)
 vs=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat')
 (d/'build.bat').write_text(f'@echo off\ncall "{vs}" >nul\ncl /nologo /std:c++20 /EHsc /W4 policy.cpp /Fe:policy.exe\n')
 subprocess.run(['cmd','/c',str(d/'build.bat')],cwd=d,check=True,capture_output=True)
 subprocess.run([str(d/'policy.exe'),str(host),str(maps)],check=True)
 assert fixture.read_bytes()==b'maps'
 junction.rmdir()
