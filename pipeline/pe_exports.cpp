#include "pe_exports.h"

#include "candidate.h"

#include <fstream>
#include <stdexcept>
#include <vector>

#include <windows.h>

namespace pipeline {

std::wstring resolveAbsoluteDllPath(const std::wstring& dllPath) {
    wchar_t buffer[MAX_PATH]{};
    const DWORD length = GetFullPathNameW(dllPath.c_str(), MAX_PATH, buffer, nullptr);
    if (length == 0 || length >= MAX_PATH) {
        throw std::runtime_error("Failed to resolve absolute DLL path.");
    }
    return buffer;
}

namespace {

std::uint32_t rvaToOffset(const std::vector<std::uint8_t>& /*image*/,
                          const IMAGE_NT_HEADERS64* nt,
                          std::uint32_t rva) {
    const auto* section = IMAGE_FIRST_SECTION(nt);
    for (WORD index = 0; index < nt->FileHeader.NumberOfSections; ++index) {
        const IMAGE_SECTION_HEADER& header = section[index];
        const std::uint32_t virtualSize = header.Misc.VirtualSize;
        if (rva >= header.VirtualAddress && rva < header.VirtualAddress + virtualSize) {
            return rva - header.VirtualAddress + header.PointerToRawData;
        }
    }
    throw std::runtime_error("Export RVA does not map to any PE section.");
}

template <typename T>
const T* offsetPtr(const std::vector<std::uint8_t>& image, std::uint32_t offset) {
    if (offset + sizeof(T) > image.size()) {
        throw std::runtime_error("PE image offset is out of range.");
    }
    return reinterpret_cast<const T*>(image.data() + offset);
}

} // namespace

std::vector<NamedExport> readNamedExports(const std::wstring& dllPath) {
    const std::wstring absolutePath = resolveAbsoluteDllPath(dllPath);

    std::ifstream input(wideToUtf8(absolutePath), std::ios::binary);
    if (!input) {
        throw std::runtime_error("DLL not found: " + wideToUtf8(absolutePath));
    }

    input.seekg(0, std::ios::end);
    const std::streamoff fileSize = input.tellg();
    if (fileSize <= 0) {
        throw std::runtime_error("DLL file is empty: " + wideToUtf8(absolutePath));
    }
    input.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> image(static_cast<std::size_t>(fileSize));
    input.read(reinterpret_cast<char*>(image.data()), fileSize);
    if (!input) {
        throw std::runtime_error("Failed to read DLL file: " + wideToUtf8(absolutePath));
    }

    if (image.size() < sizeof(IMAGE_DOS_HEADER)) {
        throw std::runtime_error("File is too small to be a valid PE image.");
    }

    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image.data());
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        throw std::runtime_error("Invalid DOS signature in PE image.");
    }
    if (static_cast<std::size_t>(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS64) > image.size()) {
        throw std::runtime_error("Invalid PE header offset.");
    }

    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image.data() + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        throw std::runtime_error("Invalid PE signature.");
    }
    if (nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        throw std::runtime_error("Only x64 DLLs are supported.");
    }

    const IMAGE_DATA_DIRECTORY& exportEntry =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (exportEntry.VirtualAddress == 0 || exportEntry.Size == 0) {
        throw std::runtime_error("This DLL has no export table.");
    }

    const std::uint32_t exportOffset = rvaToOffset(image, nt, exportEntry.VirtualAddress);
    const auto* exportDir = offsetPtr<IMAGE_EXPORT_DIRECTORY>(image, exportOffset);

    if (exportDir->NumberOfNames == 0) {
        throw std::runtime_error("No named exports found.");
    }

    const std::uint32_t namesOffset = rvaToOffset(image, nt, exportDir->AddressOfNames);
    const std::uint32_t ordinalsOffset = rvaToOffset(image, nt, exportDir->AddressOfNameOrdinals);

    std::vector<NamedExport> exports;
    exports.reserve(exportDir->NumberOfNames);

    for (DWORD index = 0; index < exportDir->NumberOfNames; ++index) {
        const std::uint32_t nameRva = *offsetPtr<DWORD>(image, namesOffset + index * sizeof(DWORD));
        const WORD nameOrdinal = *offsetPtr<WORD>(image, ordinalsOffset + index * sizeof(WORD));
        const char* exportName =
            reinterpret_cast<const char*>(image.data() + rvaToOffset(image, nt, nameRva));

        exports.push_back(NamedExport{
            exportName,
            static_cast<std::uint16_t>(nameOrdinal + exportDir->Base)
        });
    }

    if (exports.empty()) {
        throw std::runtime_error("No named exports found.");
    }
    return exports;
}

} // namespace pipeline
