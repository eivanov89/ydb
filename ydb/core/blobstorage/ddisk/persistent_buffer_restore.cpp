#include "persistent_buffer_restore.h"

#include <library/cpp/containers/absl/flat_hash_set.h>

namespace NKikimr::NDDisk {

    std::vector<size_t> SelectRestoredPersistentBufferRecords(const std::vector<TPersistentBufferRestoreCandidate>& candidates) {
        std::vector<size_t> kept;
        absl::flat_hash_set<TPersistentBufferRecordId> keys;
        for (size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i].Valid && keys.insert(candidates[i].Id).second) {
                kept.push_back(i);
            }
        }
        return kept;
    }

} // NKikimr::NDDisk
