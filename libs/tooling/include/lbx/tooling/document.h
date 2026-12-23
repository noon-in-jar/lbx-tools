#pragma once

#include <lbx/tooling/analysis.h>
#include <cstdint>
#include <string>

namespace lbx::tooling {

// An editor-independent monotonically increasing revision number. The library
// does not impose a protocol's integer width.
using DocumentVersion = std::int64_t;

class DocumentSnapshot {
public:
    DocumentSnapshot(std::string name, DocumentVersion version, std::string text,
                     Profile profile = Profile::core);
    [[nodiscard]] DocumentVersion version() const noexcept { return version_; }
    [[nodiscard]] Profile profile() const noexcept { return profile_; }
    [[nodiscard]] const std::string& text() const noexcept { return text_; }
    [[nodiscard]] const Analysis& analysis() const noexcept { return analysis_; }

private:
    DocumentVersion version_;
    Profile profile_;
    // Always retain the entire input, including malformed bytes. SourceFile's
    // independently owned valid text/prefix is available in analysis_.source.
    std::string text_;
    Analysis analysis_;
};

class Document {
public:
    Document(std::string name, DocumentVersion version, std::string text, Profile profile = Profile::core);
    [[nodiscard]] const DocumentSnapshot& snapshot() const noexcept { return snapshot_; }

    // Replace the entire snapshot only for a newer version; preserve the name
    // and profile. A rejected update leaves the original snapshot untouched.
    // References to snapshot() remain valid only until a successful replacement.
    bool replace(DocumentVersion version, std::string text);

private:
    DocumentSnapshot snapshot_;
};

} // namespace lbx::tooling
