#include "TestReport.h"

namespace nt::test {
namespace {

// As text of an attribute or element. Characters that XML cannot have become '?'.
void appendEscaped(String& xml, StringView text, bool attribute) {
    for (usize i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '&') xml += "&amp;";
        else if (c == '<') xml += "&lt;";
        else if (c == '>') xml += "&gt;";
        else if (c == '"') xml += "&quot;";
        else if (c == '\n' && attribute) xml += "&#10;";
        else if (static_cast<u8>(c) < 0x20 && c != '\n' && c != '\t') xml += '?';
        else xml += c;
    }
}

void appendAttribute(String& xml, const char* name, StringView value) {
    xml.appendFormat(" %s=\"", name);
    appendEscaped(xml, value, true);
    xml += '"';
}

struct Totals {
    u32 tests = 0, failures = 0, skipped = 0;
    f64 seconds = 0.0;
    void add(const TestResult& r) {
        ++tests;
        failures += r.failures > 0 ? 1 : 0;
        skipped += r.failures == 0 && r.skipped ? 1 : 0;
        seconds += r.seconds;
    }
    void append(String& xml) const {
        xml.appendFormat(" tests=\"%u\" failures=\"%u\" errors=\"0\" skipped=\"%u\" time=\"%.3f\"", tests, failures, skipped, seconds);
    }
};

StringView firstLine(StringView text) {
    usize end = 0;
    while (end < text.size() && text[end] != '\n') ++end;
    return text.substr(0, end);
}

void appendCase(String& xml, const TestResult& r) {
    xml += "    <testcase";
    appendAttribute(xml, "classname", r.test->suite);
    appendAttribute(xml, "name", r.test->name);
    appendAttribute(xml, "file", r.test->file);
    xml.appendFormat(" line=\"%d\" time=\"%.3f\"", r.test->line, r.seconds);
    if (r.failures == 0 && !r.skipped) {
        xml += "/>\n";
        return;
    }
    if (r.failures > 0) {
        xml += ">\n      <failure";
        appendAttribute(xml, "message", firstLine(r.messages));
        xml += '>';
        appendEscaped(xml, r.messages, false);
        xml += "</failure>\n";
    } else {
        xml += ">\n      <skipped";
        appendAttribute(xml, "message", r.messages);
        xml += "/>\n";
    }
    xml += "    </testcase>\n";
}

} // namespace

void writeJUnit(const Array<TestResult>& results, f64 seconds, String& xml) {
    Totals all;
    for (const TestResult& r : results) all.add(r);
    all.seconds = seconds;
    xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<testsuites";
    all.append(xml);
    xml += ">\n";
    for (u32 i = 0; i < results.size(); ++i) {
        const StringView suite = results[i].test->suite;
        bool written = false;
        for (u32 k = 0; k < i && !written; ++k) written = suite == StringView(results[k].test->suite);
        if (written) continue;
        Totals totals;
        for (u32 k = i; k < results.size(); ++k) {
            if (suite == StringView(results[k].test->suite)) totals.add(results[k]);
        }
        xml += "  <testsuite";
        appendAttribute(xml, "name", suite);
        totals.append(xml);
        xml += ">\n";
        for (u32 k = i; k < results.size(); ++k) {
            if (suite == StringView(results[k].test->suite)) appendCase(xml, results[k]);
        }
        xml += "  </testsuite>\n";
    }
    xml += "</testsuites>\n";
}

} // namespace nt::test
