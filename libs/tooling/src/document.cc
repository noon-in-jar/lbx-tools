#include <lbx/tooling/document.h>
#include <utility>

namespace lbx::tooling {

DocumentSnapshot::DocumentSnapshot(std::string name, DocumentVersion version, std::string text, Profile profile)
    : version_(version), profile_(profile), text_(std::move(text)),
      analysis_(analyze(std::move(name), text_, profile_)) {}

Document::Document(std::string name, DocumentVersion version, std::string text, Profile profile)
    : snapshot_(std::move(name), version, std::move(text), profile) {}

bool Document::replace(DocumentVersion version, std::string text) {
    if (version <= snapshot_.version()) return false;
    // Analyze before replacing: failures cannot partially update a snapshot.
    auto next = DocumentSnapshot(snapshot_.analysis().source.path(), version, std::move(text), snapshot_.profile());
    snapshot_ = std::move(next);
    return true;
}

} // namespace lbx::tooling
