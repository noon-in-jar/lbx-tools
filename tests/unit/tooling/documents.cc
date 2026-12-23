#include <lbx/tooling/document.h>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
}
int main() {
    try {
        using namespace lbx;
        using namespace lbx::tooling;
        const std::string valid = "return <A title=\"\xc3\xa9\xf0\x9f\x98\x80\">x\r\ny</A>;";
        auto a = analyze("source.lbx", valid);
        require(a.completeSource && a.syntax.diagnostics.empty(), "valid source failed");
        std::string lossless;
        for (const auto& t : a.tokens) lossless += t.spelling;
        require(lossless == valid && a.source.text() == valid, "source/token ownership");
        Document doc("source.lbx", 1, valid);
        require(!doc.replace(1, "invalid") && !doc.replace(0, "invalid"), "stale edit accepted");
        require(doc.snapshot().text() == valid && doc.snapshot().version() == 1, "snapshot changed");
        require(doc.replace(2, "return <A></B>;"), "new edit rejected");
        require(doc.snapshot().analysis().syntax.diagnostics.at(0).code == "LBX1002", "diagnostic missing");
        require(doc.replace(3, valid) && doc.snapshot().analysis().syntax.diagnostics.empty(), "correction failed");
        const std::string invalid = "\xc3\xa9\xf0\x9f\x98\x80\xff";
        require(doc.replace(4, invalid), "encoding error snapshot rejected");
        const auto& bad = doc.snapshot().analysis();
        require(!bad.completeSource && bad.tokens.empty() && bad.syntax.diagnostics.at(0).code == "LBX1008", "invalid UTF-8 recovery");
        require(doc.snapshot().text() == invalid && bad.source.text() == invalid.substr(0, 6), "invalid bytes lost");
        require(bad.source.utf16(6).character == 3, "UTF-16 prefix");
        require(doc.replace(5, valid) && doc.snapshot().analysis().completeSource, "encoding recovery failed");
        Document lady("profile", 1, "return <A props={p} key={1}/>;", Profile::ladybyte);
        require(lady.snapshot().analysis().syntax.diagnostics.empty(), "Ladybyte profile failed");
        require(lady.replace(2, "return <A props={p} key={2}/>;") && lady.snapshot().profile() == Profile::ladybyte && lady.snapshot().analysis().syntax.diagnostics.empty(), "profile not retained");
        require(!analyze("core", lady.snapshot().text()).syntax.diagnostics.empty(), "core profile incorrect");
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    return 0;
}
