#include "export/report_exporter.h"

#include "core/crc32.h"

#include <fstream>
#include <sstream>
#include <string>

namespace bbg::export_engine {

std::string CsvReportFormatter::BuildFilename(const EquityProfile& eq) const {
    return eq.ticker + "_Financial_Analysis_" + std::string(suffix_) + ".csv";
}

std::string CsvReportFormatter::FormatPayload(const EquityProfile& eq) const {
    std::ostringstream out;
    out << "Metric,FY 2011,FY 2012,FY 2013,FY 2014,FY 2015,Current/LTM,FY 2016 Est\n";
    for (const auto& row : eq.fa_rows) {
        out << '"' << row.name << '"';
        for (std::size_t c = 0; c < 7; ++c) {
            out << ',';
            if (row.has_val[c]) {
                out << row.values[c];
            }
        }
        out << '\n';
    }
    return out.str();
}

std::string HtmlReportFormatter::BuildFilename(const EquityProfile& eq) const {
    return eq.ticker + "_Bloomberg_Report.html";
}

std::string HtmlReportFormatter::FormatPayload(const EquityProfile& eq) const {
    std::ostringstream out;
    out << "<html><head><title>" << eq.full_name << " - FA Report</title>"
        << "<style>body{background:#000;color:#f59e24;font-family:Consolas,monospace;padding:20px;}"
        << "table{border-collapse:collapse;width:100%;}th,td{border:1px solid #333;padding:6px;text-align:right;}"
        << "th{background:#94121c;color:#fff;}td:first-child{text-align:left;}</style></head><body>"
        << "<h2>BLOOMBERG PROFESSIONAL TERMINAL — " << eq.full_name << " (FA)</h2>"
        << "<p>Last Price: $" << eq.last_price << " | Volume: " << eq.volume << "</p>"
        << "<table><tr><th>In Millions of USD</th><th>FY 2011</th><th>FY 2012</th><th>FY 2013</th>"
        << "<th>FY 2014</th><th>FY 2015</th><th>Current/LTM</th><th>FY 2016 Est</th></tr>";
    for (const auto& row : eq.fa_rows) {
        out << "<tr><td>" << row.name << "</td>";
        for (std::size_t c = 0; c < 7; ++c) {
            out << "<td>";
            if (row.has_val[c]) {
                out << row.values[c];
            }
            out << "</td>";
        }
        out << "</tr>";
    }
    out << "</table></body></html>";
    return out.str();
}

std::unique_ptr<IReportFormatter> CreateReportFormatter(ExportFormat format) {
    switch (format) {
    case ExportFormat::Csv:
        return std::make_unique<CsvReportFormatter>("CSV");
    case ExportFormat::Xltp:
        return std::make_unique<CsvReportFormatter>("XLTP");
    case ExportFormat::Html:
        return std::make_unique<HtmlReportFormatter>();
    }
    return std::make_unique<CsvReportFormatter>("CSV");
}

std::expected<ExportResult, ExportError> ExportWithFormatter(
    const EquityProfile& eq, const IReportFormatter& formatter,
    const std::filesystem::path& output_dir) {
    std::error_code ec;
    std::filesystem::create_directories(output_dir, ec);
    if (ec) {
        return std::unexpected(ExportError::DirectoryCreationFailed);
    }

    const std::string filename = formatter.BuildFilename(eq);
    const std::string payload = formatter.FormatPayload(eq);

    const std::filesystem::path target_path = output_dir / filename;
    std::ofstream out(target_path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return std::unexpected(ExportError::FileOpenFailed);
    }

    out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    out.flush();
    if (!out.good()) {
        return std::unexpected(ExportError::WriteFailed);
    }

    ExportResult result;
    result.file_path = std::filesystem::absolute(target_path, ec);
    if (ec) {
        result.file_path = target_path;
    }
    result.crc32 = Crc32(payload);
    result.bytes_written = payload.size();
    return result;
}

std::expected<ExportResult, ExportError> ExportFinancialAnalysis(
    const EquityProfile& eq, ExportFormat format, const std::filesystem::path& output_dir) {
    const auto formatter = CreateReportFormatter(format);
    return ExportWithFormatter(eq, *formatter, output_dir);
}

} // namespace bbg::export_engine
