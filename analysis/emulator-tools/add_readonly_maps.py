from pathlib import Path
p=Path(__file__).parent/'cerf-source'/'cerf'
def edit(name,old,new):
    f=p/name; s=f.read_text(); assert old in s,name; f.write_text(s.replace(old,new))
edit('core/device_config.h','    std::string share_folder;','    std::string share_folder;\n    std::string azera_readonly_map_folder;')
edit('core/config_mutable_fields.h','    config.share_folder.clear();','    config.share_folder.clear();\n    config.azera_readonly_map_folder.clear();')
edit('core/config_mutable_fields.h','    if (!ga.contains("share_folder")) return;', '''#ifdef CERF_AZERA_OAT
    if (ga.contains("azera_readonly_map_folder")) {
        const auto& maps = ga["azera_readonly_map_folder"];
        if (!maps.is_string()) CfgFatal(path, "azera_readonly_map_folder must be a string");
        config.azera_readonly_map_folder = maps.get<std::string>();
    }
#endif
    if (!ga.contains("share_folder")) return;''')
edit('core/folder_share_config.h','    std::wstring MountPoint() const', '    std::wstring ReadOnlyMapRoot() const { std::lock_guard<std::mutex> lk(mtx_); return readonly_map_root_; }\n    std::wstring MountPoint() const')
edit('core/folder_share_config.h','    std::wstring          host_root_;','    std::wstring          host_root_;\n    std::wstring          readonly_map_root_;')
edit('core/folder_share_config.cpp','    const auto& cfg = emu_.Get<DeviceConfig>();', '''    const auto& cfg = emu_.Get<DeviceConfig>();
#ifdef CERF_AZERA_OAT
    {
        std::lock_guard<std::mutex> lk(mtx_);
        readonly_map_root_ = Utf8ToWide(cfg.azera_readonly_map_folder.c_str());
    }
#endif''')
edit('peripherals/cerf_virt/folder_share_path.h','std::wstring& out) const;', 'std::wstring& out, bool writable = false) const;')
edit('peripherals/cerf_virt/folder_share_path.cpp','std::wstring& out) const {','std::wstring& out, bool writable) const {')
edit('peripherals/cerf_virt/folder_share_path.cpp','    out.assign(full);', '''#ifdef CERF_AZERA_OAT
    const std::wstring alias = root + L"\\\\__maps_DiskA2";
    const size_t alen = alias.size();
    if (_wcsnicmp(full, alias.c_str(), alen) == 0 &&
        (full[alen] == L'\\\\' || full[alen] == 0)) {
        if (writable) return CerfVirt::kErrorWriteProtect;
        std::wstring maps = emu_.Get<FolderShareConfig>().ReadOnlyMapRoot();
        if (maps.empty()) return CerfVirt::kErrorPathNotFound;
        wchar_t maproot[MAX_PATH];
        DWORD mn = GetFullPathNameW(maps.c_str(), MAX_PATH, maproot, nullptr);
        if (!mn || mn >= MAX_PATH) return CerfVirt::kErrorInvalidName;
        maps.assign(maproot);
        while (!maps.empty() && maps.back() == L'\\\\') maps.pop_back();
        // Reject junctions/symlinks throughout the external tree. The alias
        // is resolved by the host, without creating any host filesystem link.
        std::wstring result = maps + (full + alen);
        for (size_t i = 3; i <= result.size(); ++i) {
            if (i != result.size() && result[i] != L'\\\\') continue;
            const DWORD attrs = GetFileAttributesW(result.substr(0, i).c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT))
                return CerfVirt::kErrorAccessDenied;
        }
        out = std::move(result);
        return CerfVirt::kErrorNoError;
    }
#endif
    out.assign(full);''')
f=p/'peripherals/cerf_virt/folder_share_files.cpp'; s=f.read_text()
# Create and Open deny write resolution; existing read handles cannot Write/SetEOF
# because the host opens them with GENERIC_READ only.
start=s.index('uint16_t FolderShareFiles::Create('); end=s.index('uint16_t FolderShareFiles::Read(')
part=s[start:end]; part=part.replace('pb.fLfn.fNameLength, path);','pb.fLfn.fNameLength, path, true);',1)
part=part.replace('pb.fLfn.fNameLength, path);','pb.fLfn.fNameLength, path, (pb.fOpenMode & 0x03u) != kOpenAccessReadOnly);',1)
s=s[:start]+part+s[end:]; f.write_text(s)
f=p/'peripherals/cerf_virt/folder_share_dir.cpp'; s=f.read_text(); start=s.index('uint16_t FolderShareDir::MkDir('); end=s.index('uint16_t FolderShareDir::CloseFind(')
part=s[start:end].replace('pb.fLfn.fNameLength, path);','pb.fLfn.fNameLength, path, true);').replace('pb.fLfn.fNameLength, src);','pb.fLfn.fNameLength, src, true);').replace('pb.fLfn.fName2Length, dst);','pb.fLfn.fName2Length, dst, true);')
f.write_text(s[:start]+part+s[end:])
