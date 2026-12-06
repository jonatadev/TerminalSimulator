#pragma once

#include "core/market_types.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>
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

/**
 * @brief Strategy interface for serializing financial analysis reports into arbitrary formats.
 */
class IReportFormatter {
public:
    virtual ~IReportFormatter() = default;

    [[nodiscard]] virtual std::string BuildFilename(const EquityProfile& eq) const = 0;
    [[nodiscard]] virtual std::string FormatPayload(const EquityProfile& eq) const = 0;
};

/**
 * @brief CSV / Excel (XLTP) report formatting strategy.
 */
class CsvReportFormatter final : public IReportFormatter {
public:
    explicit CsvReportFormatter(std::string_view suffix = "CSV") noexcept : suffix_(suffix) {}

    [[nodiscard]] std::string BuildFilename(const EquityProfile& eq) const override;
    [[nodiscard]] std::string FormatPayload(const EquityProfile& eq) const override;

private:
    std::string_view suffix_;
};

/**
 * @brief Standalone dark-themed HTML report formatting strategy.
 */
class HtmlReportFormatter final : public IReportFormatter {
public:
    [[nodiscard]] std::string BuildFilename(const EquityProfile& eq) const override;
    [[nodiscard]] std::string FormatPayload(const EquityProfile& eq) const override;
};

[[nodiscard]] std::unique_ptr<IReportFormatter> CreateReportFormatter(ExportFormat format);

[[nodiscard]] std::expected<ExportResult, ExportError> ExportWithFormatter(
    const EquityProfile& eq, const IReportFormatter& formatter,
    const std::filesystem::path& output_dir = "exports");

[[nodiscard]] std::expected<ExportResult, ExportError> ExportFinancialAnalysis(
    const EquityProfile& eq, ExportFormat format,
    const std::filesystem::path& output_dir = "exports");

} // namespace bbg::export_engine
