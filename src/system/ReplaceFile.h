#pragma once

#include <string>

// Staged and final files must be siblings. Never overwrite an earlier recovery copy.
// A failed rollback leaves the original at backup, even if the card goes offline.
template <class FileStore>
bool commitReplacement(FileStore& storage, const std::string& staged, const std::string& target) {
  const std::string backup = target + ".inx-backup";
  const bool replacing = storage.exists(target.c_str());
  if (replacing && (storage.exists(backup.c_str()) || !storage.rename(target.c_str(), backup.c_str()))) {
    return false;
  }
  if (!storage.rename(staged.c_str(), target.c_str())) {
    if (replacing) storage.rename(backup.c_str(), target.c_str());
    return false;
  }
  if (replacing) storage.remove(backup.c_str());
  return true;
}
