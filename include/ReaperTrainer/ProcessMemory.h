#pragma once

#include <Windows.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <vector>

class ProcessMemory
{
    public:
    // Lifecycle
    ProcessMemory() = default;
    ProcessMemory(const ProcessMemory&) = delete;
    ProcessMemory(ProcessMemory&& other) noexcept;
    ~ProcessMemory();
    ProcessMemory& operator=(const ProcessMemory&) = delete;
    ProcessMemory& operator=(ProcessMemory&& other) noexcept;

    // Accessors
    inline bool canWrite() const noexcept { return canWrite_; }

    inline bool isOpen() const noexcept { return processHandle_ != nullptr; }

    bool isRunning() const noexcept;

    inline DWORD processId() const noexcept { return processId_; }

    // Connection
    static std::optional<ProcessMemory> open(
        DWORD processId,
        bool requestWriteAccess,
        DWORD& systemError);

    // Memory access
    bool readBytes(
        std::uintptr_t address,
        void* destination,
        std::size_t size,
        DWORD& systemError) const;
    bool writeBytes(
        std::uintptr_t address,
        const void* source,
        std::size_t size,
        DWORD& systemError) const;

    // Memory scanning
    std::vector<std::uintptr_t> findVtableInstances(
        std::uintptr_t vtableAddress,
        std::size_t maximumInstances,
        DWORD& systemError) const;

    // Typed memory access
    template <typename Value>
    bool readValue(std::uintptr_t address, Value& value, DWORD& systemError) const
    {
        static_assert(std::is_trivially_copyable_v<Value>);
        return readBytes(address, &value, sizeof(Value), systemError);
    }

    template <typename Value>
    bool writeValue(std::uintptr_t address, const Value& value, DWORD& systemError) const
    {
        static_assert(std::is_trivially_copyable_v<Value>);
        return writeBytes(address, &value, sizeof(Value), systemError);
    }

    protected:
    // Lifecycle
    ProcessMemory(HANDLE processHandle, DWORD processId, bool canWrite) noexcept;

    // Connection helper
    void close() noexcept;

    // Memory scanning helper
    static bool isReadableProtection(DWORD protection);

    private:
    HANDLE processHandle_{};
    DWORD processId_{};
    bool canWrite_{};
};
