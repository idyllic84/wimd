#include "diagram.h"
#include <windows.h>
#include <filesystem>

namespace {
struct Handle {
    HANDLE value = nullptr;
    Handle() = default;
    Handle(const Handle&) = delete;
    void close() {
        if (value) CloseHandle(value);
        value = nullptr;
    }
    ~Handle() { close(); }
};
}

std::string Diagrams::png(std::string_view source, bool dark) {
    if (source.empty() || source.size() > 32768 || remaining-- <= 0) return {};
    const auto start = GetTickCount64();
    if (!deadline) deadline = start + 12000;
    if (start >= deadline) return {};

    wchar_t path[32768];
    DWORD len = GetModuleFileNameW(nullptr, path, 32768);
    if (!len || len >= 32768) return {};
    const auto helper = std::filesystem::path(path).parent_path() / L"wimd-mermaid.exe";
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    Handle input, writer, reader, output;
    if (!CreatePipe(&input.value, &writer.value, &sa, 65536) ||
        !CreatePipe(&reader.value, &output.value, &sa, 262144) ||
        !SetHandleInformation(writer.value, HANDLE_FLAG_INHERIT, 0) ||
        !SetHandleInformation(reader.value, HANDLE_FLAG_INHERIT, 0)) return {};

    STARTUPINFOW si{sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = input.value;
    si.hStdOutput = output.value;
    PROCESS_INFORMATION pi{};
    wchar_t darkCommand[] = L"wimd-mermaid.exe --dark";
    if (!CreateProcessW(helper.c_str(), dark ? darkCommand : nullptr, nullptr, nullptr, TRUE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return {};
    CloseHandle(pi.hThread);
    Handle process;
    process.value = pi.hProcess;
    input.close();
    output.close();
    DWORD sent = 0;
    const bool ok = WriteFile(writer.value, source.data(), static_cast<DWORD>(source.size()),
                              &sent, nullptr) && sent == source.size();
    writer.close();

    std::string bytes;
    while (ok && bytes.size() < 4 * 1024 * 1024) {
        const auto now = GetTickCount64();
        if (now >= deadline || now - start > 5000) break;
        DWORD available = 0;
        PeekNamedPipe(reader.value, nullptr, 0, nullptr, &available, nullptr);
        if (available) {
            char buffer[32768];
            DWORD count = 0;
            if (!ReadFile(reader.value, buffer, sizeof(buffer), &count, nullptr) || !count) break;
            bytes.append(buffer, count);
        } else if (WaitForSingleObject(process.value, 10) == WAIT_OBJECT_0) {
            // The child may have written its final chunk during the wait.
            if (PeekNamedPipe(reader.value, nullptr, 0, nullptr, &available, nullptr) && available)
                continue;
            DWORD status = 1;
            if (GetExitCodeProcess(process.value, &status) && !status && bytes.size() >= 24 &&
                bytes.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0) return bytes;
            return {};
        }
    }
    TerminateProcess(process.value, 1);
    return {};
}
