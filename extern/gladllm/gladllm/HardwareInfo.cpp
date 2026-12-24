#include "gladllm/HardwareInfo.h"

#include <algorithm>

#if defined(Q_OS_WIN)
#include <windows.h>
#elif defined(Q_OS_MACOS) || defined(Q_OS_LINUX)
#include <unistd.h>
#if defined(Q_OS_MACOS)
#include <sys/sysctl.h>
#endif
#endif

#include "gladllm/ByteSize.h"

namespace gladllm {
namespace {

constexpr quint32 kNvidiaVendorId = 0x10DE;
constexpr double kMemoryBudgetFactor = 0.9;

}  // namespace

qint64 HardwareReport::memoryBudgetBytes() const
{
    const qint64 memory = primaryGpuMemoryBytes() > 0 ? primaryGpuMemoryBytes() : ramBytes;
    if (memory <= 0)
        return 0;
    return static_cast<qint64>(static_cast<double>(memory) * kMemoryBudgetFactor);
}

HardwareInfo::HardwareInfo(QObject *parent) : QObject(parent), m_report(detect()) {}

HardwareReport HardwareInfo::detect()
{
    static const HardwareReport report = [] {
        HardwareReport r;
        r.adapters = detectAdapters();
        r.ramBytes = systemPhysicalRamBytes();
        return r;
    }();
    return report;
}

QString HardwareInfo::recommendedBackendFor(const QString &osTag, const QList<GpuAdapter> &adapters)
{
    if (osTag != QLatin1String("win") && osTag != QLatin1String("linux"))
        return QStringLiteral("cpu");
    const bool nvidia = std::any_of(adapters.cbegin(), adapters.cend(), [](const GpuAdapter &a) { return a.vendorId == kNvidiaVendorId; });
    if (nvidia)
        return QStringLiteral("cuda");
    if (!adapters.isEmpty())
        return QStringLiteral("vulkan");
    return QStringLiteral("cpu");
}

QString HardwareInfo::vramLabel() const
{
    return formatBytes(m_report.primaryGpuMemoryBytes());
}

QString HardwareInfo::ramLabel() const
{
    return formatBytes(m_report.ramBytes);
}

QString HardwareInfo::memoryLabel() const
{
    return m_report.primaryGpuMemoryBytes() > 0 ? vramLabel() : ramLabel();
}

qint64 systemPhysicalRamBytes()
{
#if defined(Q_OS_WIN)
    MEMORYSTATUSEX st;
    st.dwLength = sizeof(st);
    if (GlobalMemoryStatusEx(&st))
        return static_cast<qint64>(st.ullTotalPhys);
    return 0;
#elif defined(Q_OS_MACOS)
    int64_t mem = 0;
    size_t len = sizeof(mem);
    if (sysctlbyname("hw.memsize", &mem, &len, nullptr, 0) == 0)
        return static_cast<int64_t>(mem);
    return 0;
#elif defined(Q_OS_LINUX)
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long pageSize = sysconf(_SC_PAGE_SIZE);
    if (pages > 0 && pageSize > 0)
        return static_cast<qint64>(pages) * pageSize;
    return 0;
#else
    return 0;
#endif
}

}  // namespace gladllm
