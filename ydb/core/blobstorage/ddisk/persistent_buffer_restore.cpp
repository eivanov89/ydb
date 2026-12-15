#include "persistent_buffer_restore.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace NKikimr::NDDisk {

    // Restore replays the data headers as a log, newest write first. A write to a key reaches the disk only
    // while the key has no live record, and a sector is allocated to a new header only after its previous
    // owner freed it. So a header with a greater sequence supersedes every older header that shares its key
    // or any of its sectors, whether or not the newer header's data is intact: an intact older copy is either
    // a failed attempt, an erased record, or a record whose freed sectors were reused.
    //
    // Headers written before the sequence was introduced carry 0. Among equal sequences (batch siblings and
    // legacy headers) only the key is checked, and the first valid candidate in scan order wins.
    std::vector<size_t> SelectRestoredPersistentBufferRecords(const std::vector<TPersistentBufferRestoreCandidate>& candidates) {
        std::vector<size_t> order(candidates.size());
        for (size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
        }
        std::stable_sort(order.begin(), order.end(), [&](size_t x, size_t y) {
            const auto& cx = candidates[x];
            const auto& cy = candidates[y];
            if (cx.Sequence != cy.Sequence) {
                return cx.Sequence > cy.Sequence;
            }
            return cx.Valid && !cy.Valid;
        });

        std::vector<size_t> kept;
        std::unordered_set<TPersistentBufferRecordId> claimedKeys;
        // Sector location -> the greatest sequence of a header that uses it.
        std::unordered_map<TPersistentBufferLocation, ui64> claimedSectors;
        for (const size_t i : order) {
            const auto& candidate = candidates[i];
            bool superseded = !claimedKeys.insert(candidate.Id).second;
            for (const auto& sector : candidate.Record.Sectors) {
                const TPersistentBufferLocation location{static_cast<ui32>(sector.ChunkIdx), static_cast<ui32>(sector.SectorIdx)};
                const auto [it, inserted] = claimedSectors.try_emplace(location, candidate.Sequence);
                if (!inserted && it->second > candidate.Sequence) {
                    superseded = true;
                }
            }
            if (!superseded && candidate.Valid) {
                kept.push_back(i);
            }
        }
        std::sort(kept.begin(), kept.end());
        return kept;
    }

} // NKikimr::NDDisk
