#include "halo2/menu_world_vertex_catalog.hpp"
#include "menu_world_vertex_metadata.generated.hpp"
#include <openssl/evp.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace halo2 {
const MenuWorldVertexMetadataEntry &menu_world_vertex_metadata_lookup(
    std::span<const std::byte> bytes,const SourceVertexDeclaration& declaration) {
    if(bytes.empty() || declaration.class_index>6 || declaration.semantics.empty() || declaration.semantics.size()>16)
        throw UnsupportedVertexProgram("Raw vertex metadata requires its complete original program/declaration identity");
    // Success authenticates these exact bytes and ordered input semantics.
    // Caller buffers can be reused or mutated between consecutive draws.
    // Only the generated catalog row has a permanent identity.
    constexpr auto largest=std::ranges::max_element(generated_menu_world_vertex_metadata::entries,
        {},&MenuWorldVertexMetadataEntry::program_bytes)->program_bytes;
    struct Match {
        const MenuWorldVertexMetadataEntry* row{};
        std::array<std::byte,largest> program;
    };
    static const bool reference=[] {
        const auto* raw=std::getenv("HALO2_REFERENCE_RAW_VERTEX_METADATA");
        const auto* shadows=std::getenv("HALO2_REFERENCE_SHADOW_COLLECTION");
        return (raw && *raw) || (shadows && *shadows);
    }();
    static thread_local std::array<Match,8> recent{};
    static thread_local unsigned next{};
    if(!reference)for(const auto& match:recent) {
        const auto* row=match.row;
        if(row && row->class_index==declaration.class_index && row->program_bytes==bytes.size() &&
           std::ranges::equal(row->semantics,declaration.semantics) &&
           !std::memcmp(match.program.data(),bytes.data(),bytes.size()))return *row;
    }
    std::array<unsigned char,32> digest{};unsigned size{};
    if(EVP_Digest(bytes.data(),bytes.size(),digest.data(),&size,EVP_sha256(),nullptr)!=1 || size!=digest.size())
        throw FormatError("Cannot hash complete raw vertex metadata identity");
    constexpr std::string_view alphabet="0123456789abcdef";
    std::array<char,64> text{};
    for(unsigned index=0;index<digest.size();++index) {
        text[index*2]=alphabet[digest[index]>>4];text[index*2+1]=alphabet[digest[index]&15];
    }
    const std::string_view identity(text.data(),text.size());
    const MenuWorldVertexMetadataEntry* selected=nullptr;
    // The generator sorts by class and digest before semantics. Inspect
    // the entire matching run, including ambiguous declarations.
    constexpr auto key=[](const auto& row){return std::pair{row.class_index,row.program_sha256};};
    const auto& entries=generated_menu_world_vertex_metadata::entries;
    static_assert(std::ranges::is_sorted(generated_menu_world_vertex_metadata::entries,{},key));
    const auto wanted=std::pair{declaration.class_index,identity};
    auto first=reference?entries.begin():std::ranges::lower_bound(entries,wanted,{},key);
    for(;first!=entries.end();++first) {
        const auto& row=*first;
        if(!reference && key(row)!=wanted)break;
        if(row.class_index!=declaration.class_index || row.program_bytes!=bytes.size() || row.program_sha256!=identity ||
           !std::ranges::equal(row.semantics,declaration.semantics))continue;
        if(selected)throw FormatError("Raw vertex metadata identity is ambiguous");
        selected=&row;
    }
    if(!selected)throw UnsupportedVertexProgram("Raw vertex program/declaration has no immutable native metadata");
    if(!reference) {
        auto& match=recent[next++%recent.size()];
        std::memcpy(match.program.data(),bytes.data(),bytes.size());
        match.row=selected;
    }
    return *selected;
}
} // namespace halo2
