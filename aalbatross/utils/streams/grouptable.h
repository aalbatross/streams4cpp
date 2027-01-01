#ifndef INCLUDED_STREAMS4CPP_GROUPTABLE_H_
#define INCLUDED_STREAMS4CPP_GROUPTABLE_H_

#include "collector.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace aalbatross::utils::streams {
/**
 * \class GroupTable
 * \brief Insert-only hash table used to accumulate one state per key while grouping.
 *
 * Entries are stored contiguously in the order their keys were first seen, and are located through an
 * open addressing index. This avoids a memory allocation per key, unlike std::unordered_map.
 * @tparam K key type
 * @tparam State state accumulated for a key
 * @tparam Hash hash function of K
 * @tparam KeyEqual equality of K
 * @tparam Allocator allocator, rebound to allocate the entries
 */
template<typename K, typename State, typename Hash, typename KeyEqual, typename Allocator>
class GroupTable {
 public:
  using Entry = std::pair<K, State>;

  GroupTable(const Hash &hash, const KeyEqual &keyEqual, const Allocator &allocator)
      : dHash_(hash), dKeyEqual_(keyEqual), dEntries_(EntryAllocator(allocator)), dSlots_(std::size_t{1} << INITIAL_BITS) {}

  /**
   * \fn GroupTable takePartition(std::uint32_t partition, unsigned bits)
   * \brief moves the entries of one of 2^bits partitions to a new table. Several threads may take different partitions at the same time.
   * The new table is meant for keys of this partition only. This one must not be used any more, except for taking other partitions.
   */
  GroupTable takePartition(std::uint32_t partition, unsigned bits) {
    GroupTable result = emptyPartition(bits);
    const std::size_t mask = dSlots_.size() - 1;
    // entries are in the order of their hashes, except that they may have moved on to the next free slot
    const std::size_t partitionSize = dSlots_.size() >> bits;
    const std::size_t first = partitionSize * partition;
    const std::size_t count = partitionSize == 0 ? dSlots_.size() : partitionSize;
    for (std::size_t i = 0; i < dSlots_.size() && (i < count || dSlots_[(first + i) & mask].entry != 0); i++) {
      const Slot &slot = dSlots_[(first + i) & mask];
      if (slot.entry != 0 && slot.hash >> (HASH_BITS - bits) == partition) {
        result.dEntries_.push_back(std::move(dEntries_[slot.entry - 1]));
      }
    }
    return result;// its entries are only read, so they need no slots
  }

  /// A table without entries for the keys of one of 2^bits partitions.
  GroupTable emptyPartition(unsigned bits) const {
    GroupTable result(dHash_, dKeyEqual_, Allocator(dEntries_.get_allocator()));
    result.dPartitionBits_ = bits;
    return result;
  }

  /// Move the entries of a table with other keys to the end of this one, which can only be read from then on.
  void appendEntries(GroupTable &other) {
    if (dEntries_.empty()) {
      dEntries_.swap(other.dEntries_);
    } else {
      for (Entry &entry : other.dEntries_) {// insert() would need entries that can be assigned
        dEntries_.push_back(std::move(entry));
      }
    }
  }
  void reserveEntries(std::size_t count) { dEntries_.reserve(count); }

  /// Make room for so many keys in an empty table. This matters if they arrive in the order of their hashes: a table that is too
  /// small would get them all next to each other, and searching a free slot would take long.
  void reserveSlots(std::size_t count) {
    while (dSlots_.size() < count * 2 && dShift_ > 0) {
      dSlots_.resize(dSlots_.size() * 2);
      --dShift_;
    }
  }

  /**
   * \fn State &stateFor(Key &&key, const Supplier &supplier)
   * \brief state of the key, created by supplier the first time the key is seen.
   * The reference is valid until the next call.
   */
  template<typename Key, typename Supplier>
  State &stateFor(Key &&key, const Supplier &supplier) {
    const std::uint32_t hash = spread(dHash_(key));
    std::size_t position = positionOf(hash);
    while (dSlots_[position].entry != 0) {
      const Slot &slot = dSlots_[position];
      if (slot.hash == hash && dKeyEqual_(dEntries_[slot.entry - 1].first, key)) {
        return dEntries_[slot.entry - 1].second;
      }
      position = (position + 1) & (dSlots_.size() - 1);
    }
    if (dEntries_.size() >= MAX_ENTRIES) {
      throw std::length_error("GroupTable: too many groups");
    }
    dEntries_.emplace_back(std::forward<Key>(key), supplier());
    dSlots_[position] = Slot{hash, static_cast<std::uint32_t>(dEntries_.size())};
    if (dEntries_.size() * 2 > dSlots_.size()) {
      grow();
    }
    return dEntries_.back().second;
  }

  std::size_t size() const { return dEntries_.size(); }
  auto begin() { return dEntries_.begin(); }
  auto end() { return dEntries_.end(); }

 private:
  using EntryAllocator = typename std::allocator_traits<Allocator>::template rebind_alloc<Entry>;

  struct Slot {
    std::uint32_t hash = 0;
    std::uint32_t entry = 0;// one-based position in dEntries_, 0 if the slot is free
  };

  static constexpr unsigned INITIAL_BITS = 4;
  static constexpr unsigned HASH_BITS = 32;
  static constexpr std::size_t MAX_ENTRIES = std::size_t{1} << 30;

  // std::hash is often the identity for integers: multiply so that every bit affects the slot
  static std::uint32_t spread(std::size_t hash) {
    return static_cast<std::uint32_t>((static_cast<std::uint64_t>(hash) * 0x9E3779B97F4A7C15ULL) >> 32);
  }

  /// All keys of a partition have the same first bits, so these do not help to find a slot.
  std::size_t positionOf(std::uint32_t hash) const { return static_cast<std::uint32_t>(hash << dPartitionBits_) >> dShift_; }

  void grow() {
    std::vector<Slot> slots(dSlots_.size() * 2);
    --dShift_;
    for (const Slot &slot : dSlots_) {
      if (slot.entry != 0) {
        std::size_t position = positionOf(slot.hash);
        while (slots[position].entry != 0) {
          position = (position + 1) & (slots.size() - 1);
        }
        slots[position] = slot;
      }
    }
    dSlots_ = std::move(slots);
  }

  Hash dHash_;
  KeyEqual dKeyEqual_;
  std::vector<Entry, EntryAllocator> dEntries_;
  std::vector<Slot> dSlots_;
  unsigned dShift_ = HASH_BITS - INITIAL_BITS;
  unsigned dPartitionBits_ = 0;
};

namespace detail {
template<typename K, typename State, typename Hash, typename KeyEqual, typename Allocator>
struct MaxCombinedByWorkers<GroupTable<K, State, Hash, KeyEqual, Allocator>>
    : std::integral_constant<std::size_t, std::is_trivially_destructible_v<State> ? 4096 : 0> {};

template<typename State>
struct IsGroupTable : std::false_type {};
template<typename K, typename State, typename Hash, typename KeyEqual, typename Allocator>
struct IsGroupTable<GroupTable<K, State, Hash, KeyEqual, Allocator>> : std::true_type {};
}// namespace detail
}// namespace aalbatross::utils::streams
#endif// INCLUDED_STREAMS4CPP_GROUPTABLE_H_
