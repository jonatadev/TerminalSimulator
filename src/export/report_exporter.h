#pragma once

#include "core/market_types.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string_view>

namespace bbg::export_engine {

enum class ExportFormat : std::uint8_t {
    Csv = 0,
    Xltp = 1,
    Html = 2,
};

enum class ExportError : std::uint8_t {
    DirectoryCreationFailed = 0,
    FileOpenFailed = 1,
    WriteFailed = 2,
};

[[nodiscard]] constexpr std::string_view ToString(ExportError err) noexcept {
    switch (err) {
    case ExportError::DirectoryCreationFailed:
        return "Failed to create export output directory";
    case ExportError::FileOpenFailed:
        return "Failed to open export file for writing";
    case ExportError::WriteFailed:
        return "Failed while writing export payload to disk";
    }
    return "Unknown export error";
}

struct ExportResult {
    std::filesystem::path file_path;
    std::uint32_t crc32 = 0;
    std::size_t bytes_written = 0;
};

[[nodiscard]] std::expected<ExportResult, ExportError> ExportFinancialAnalysis(
    const EquityProfile& eq, ExportFormat format,
    const std::filesystem::path& output_dir = "exports");

} // namespace bbg::export_engine
