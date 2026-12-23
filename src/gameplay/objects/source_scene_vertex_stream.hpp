#pragma once
#include "halo2/cache.hpp"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

namespace halo2 {

// A revision identifies one completely published, immutable sequence of
// vertices. It is local to this process, never a datum, pointer or pose hash.
// A producer discards it before reposing or restoring its backing storage.
inline std::uint64_t source_vertex_revision() {
    static std::atomic<std::uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

// One ordered stream per local view. Prefixes (decals) and suffixes
// (bodies, weapons) have independent producers. Water can update its
// positions in place. Unchanged machines, props and scenery reuse all bytes.
// The same owner holds storage until draw completion. No asset span survives.
class SourceSceneVertexStream {
    static_assert(std::is_trivially_copyable_v<Vertex>);
    static constexpr auto no_override = std::numeric_limits<unsigned>::max();
    struct Range {
        std::uint64_t revision;
        std::size_t first, source, count;
        unsigned material;
        bool operator==(const Range &) const = default;
    };
    std::vector<Range> ranges_;
    std::size_t used_{}, next_{};
    std::vector<Vertex> *destination_{};
    bool writing_{}, verify_{};
    std::uint64_t reused_{}, written_{};
public:
    std::vector<Vertex> prefix;

    void begin(std::vector<Vertex> &out, bool verify = false) {
        if (writing_ || destination_ != &out || out.size() < used_) ranges_.clear();
        writing_ = true;
        destination_ = &out;
        used_ = next_ = 0;
        verify_ = verify;
        append(out, prefix, 0);
    }

    std::size_t size() const noexcept { return used_; }
    std::uint64_t reused() const noexcept { return reused_; }
    std::uint64_t written() const noexcept { return written_; }

    // Reuse requires the exact same source slice, slot, length and destination.
    // An inserted or dropped section cannot cause a stale tail to be submitted.
    void append(std::vector<Vertex> &out, std::span<const Vertex> vertices,
                std::uint64_t revision, std::size_t first = 0, unsigned material = no_override) {
        const auto start = used_;
        if (!stage(out, vertices, revision, first, material) || !verify_) return;
        for (std::size_t i=0; i<vertices.size(); ++i) {
            auto v = vertices[i];
            if (material != no_override) v.material = material;
            if (std::memcmp(&v, &out[start + i], sizeof(Vertex)))
                throw FormatError("Retained scene vertices differ from current selection");
        }
    }

    // The revision identifies immutable source attributes. The writer
    // owns every change to this range and publishes the current positions
    // before returning. A changed offset always installs fresh source bytes.
    template<class Place, class Reference>
    void append_placed(std::vector<Vertex> &out, std::span<const Vertex> vertices,
                       std::uint64_t revision, Place place, Reference reference) {
        if (vertices.empty()) return;
        const auto start = used_;
        const bool retained = stage(out, vertices, revision, 0, no_override);
        const auto target = std::span(out).subspan(start, vertices.size());
        place(target, retained);
        if (verify_) {
            auto expected = std::vector<Vertex>(vertices.begin(), vertices.end());
            reference(std::span(expected));
            if (std::memcmp(expected.data(), target.data(), target.size_bytes()))
                throw FormatError("Retained scene placement differs from full placement");
        }
    }

    void finish(std::vector<Vertex> &out) {
        if (!writing_ || &out != destination_ || out.size() < used_) throw FormatError("Scene stream lost its destination");
        out.resize(used_);
        ranges_.resize(next_);
        writing_ = false;
    }
private:
    bool stage(std::vector<Vertex> &out, std::span<const Vertex> vertices,
               std::uint64_t revision, std::size_t first, unsigned material) {
        if (!writing_ || &out != destination_ || out.size() < used_) throw FormatError("Scene stream lost its destination");
        if (vertices.empty()) return false;
        const auto n = vertices.size();
        if (n > out.max_size() - used_) throw FormatError("Scene vertex count overflow");
        const auto end = used_ + n;
        const Range current{revision, used_, first, n, material};
        const bool reuse = revision && next_ < ranges_.size() && ranges_[next_] == current && end <= out.size();
        if (reuse) reused_ += n;
        else {
            // Do not value-initialize the growing tail just to overwrite it.
            const auto replace = std::min(n, out.size() - used_);
            if (replace) std::memcpy(out.data() + used_, vertices.data(), replace * sizeof(Vertex));
            if (replace < n) out.insert(out.end(), vertices.begin() + replace, vertices.end());
            if (material != no_override)
                for (auto i=used_; i<end; ++i) out[i].material = material;
            if (next_ == ranges_.size()) ranges_.push_back(current);
            else ranges_[next_] = current;
            written_ += n;
        }
        used_ = end;
        ++next_;
        return reuse;
    }
};
} // namespace halo2
