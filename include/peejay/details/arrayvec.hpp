//===- include/peejay/details/arrayvec.hpp ----------------*- mode: C++ -*-===//
//*                                             *
//*   __ _ _ __ _ __ __ _ _   ___   _____  ___  *
//*  / _` | '__| '__/ _` | | | \ \ / / _ \/ __| *
//* | (_| | |  | | | (_| | |_| |\ V /  __/ (__  *
//*  \__,_|_|  |_|  \__,_|\__, | \_/ \___|\___| *
//*                       |___/                 *
//===----------------------------------------------------------------------===//
// Copyright © 2026 Paul Bowen-Huggett
//
// Permission is hereby granted, free of charge, to any person obtaining
// a copy of this software and associated documentation files (the
// “Software”), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
// LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
// OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
// WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//
// SPDX-License-Identifier: MIT
//===----------------------------------------------------------------------===//
/// \file arrayvec.hpp
/// \brief Provides a sequence container, arrayvec<>, that encapsulates
///   dynamically sized arrays within a fixed size container.
#ifndef PEEJAY_DETAILS_ARRAYVEC_HPP
#define PEEJAY_DETAILS_ARRAYVEC_HPP

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <stdexcept>

#include "peejay/details/pointer_based_iterator.hpp"
#include "peejay/details/uinteger.hpp"

namespace peejay {
namespace details {

//*           _                   *
//*  __ ___ _| |__  __ _ ___ ___  *
//* / _` \ V / '_ \/ _` (_-</ -_) *
//* \__,_|\_/|_.__/\__,_/__/\___| *
//*                               *
/// \brief The implementation of arrayvec<> operations which do not depend on the container's capacity.
///
/// \tparam T  The type of the container's elements.
template <typename T> class avbase {
protected:
  /// An iterator over the container's elements.
  using pbi = pointer_based_iterator<T>;

  /// Destroys the elements that an operation has appended to the container unless release() is called. This undoes
  /// the operation if constructing one of the elements throws. An RAII type is used, rather than try/catch, so that
  /// the code can be compiled with exceptions disabled.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  template <std::integral SizeType> class rollback {
  public:
    /// \param begin  The start of the array data.
    /// \param size  The container's size, which the operation must increase as it constructs each element. A rollback
    ///   restores the value that it has now.
    rollback(pbi const begin, SizeType* const size) noexcept : begin_{begin}, size_{size}, original_size_{*size} {}
    rollback(rollback const&) = delete;
    rollback(rollback&&) = delete;
    ~rollback() noexcept {
      if (size_ != nullptr) {
        avbase::clear(size_, begin_ + original_size_, begin_ + *size_);
      }
    }
    rollback& operator=(rollback const&) = delete;
    rollback& operator=(rollback&&) = delete;

    /// Keeps the new elements. Called once the operation has succeeded.
    void release() noexcept { size_ = nullptr; }

  private:
    pbi begin_;
    SizeType* size_;
    SizeType original_size_;
  };

  /// Constructs the elements of the container from the range [\p first, \p last). If an exception is thrown,
  /// any elements that have been constructed are destroyed.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \tparam InputIterator  A type which satisfies std::input_iterator<>.
  /// \param begin  The start of the (uninitialized) array data.
  /// \param size  On exit, the number of elements constructed.
  /// \param capacity  The maximum number of elements that the container can hold. The range must not hold more
  ///   elements than this.
  /// \param first  The start of the range from which to copy the elements.
  /// \param last  The end of the range from which to copy the elements.
  template <std::integral SizeType, std::input_iterator InputIterator>
  static void init(pbi begin, SizeType* size, std::size_t capacity, InputIterator first,
                   InputIterator last) noexcept(std::is_nothrow_constructible_v<T, decltype(*first)>);

  /// Constructs \p count elements of the container. If an exception is thrown, any elements that have been
  /// constructed are destroyed.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \tparam Args  The types of the arguments passed to the T constructor.
  /// \param begin  The start of the (uninitialized) array data.
  /// \param size  On exit, the number of elements constructed.
  /// \param count  The number of elements to construct.
  /// \param args  Arguments passed to the T constructor for each element.
  template <std::integral SizeType, typename... Args>
  static void init(pbi begin, SizeType* size, SizeType count,
                   Args const&... args) noexcept(std::is_nothrow_constructible_v<T, Args const&...>);

  /// Replaces the contents of a container with copies of (or values moved from) the elements of another.
  ///
  /// \tparam IsMove  True if the source elements are to be moved, false if they are to be copied.
  /// \tparam SizeType  The type of the array-vector size value.
  /// \tparam SrcType  The type of the source elements.
  /// \param destp  The start of the destination array data.
  /// \param destsize  On entry, the original size of the destination container. On exit, the new size.
  /// \param src  A pointer to the source elements and the number of source elements.
  template <bool IsMove, std::integral SizeType, typename SrcType>
  static void operator_assign(T *destp, SizeType *destsize, std::pair<SrcType *, std::size_t> const &src) noexcept(
      IsMove ? std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>
             : std::is_nothrow_copy_constructible_v<T> && std::is_nothrow_copy_assignable_v<T>);

  /// Destroys the elements in the range [\p first, \p last).
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \param size  On entry, the original size of the container. On exit, this is reduced by the number of
  ///   elements destroyed.
  /// \param first  The first element to be destroyed.
  /// \param last  The end of the range of elements to be destroyed.
  template <std::integral SizeType> static void clear(SizeType *size, pbi first, pbi last) noexcept;

  /// Resizes the container to contain \p new_size elements. If the container grows, the new elements are
  /// constructed from \p args; if an exception is thrown, the new elements are destroyed.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \tparam Args  The types of the arguments passed to the T constructor.
  /// \param begin  The start of the array data.
  /// \param size  On entry, the original size of the container. On exit, the new container size.
  /// \param new_size  The required number of elements.
  /// \param args  Arguments passed to the T constructor for each new element.
  template <std::integral SizeType, typename... Args>
  static void resize(pbi begin, SizeType* size, std::size_t new_size,
                     Args const&... args) noexcept(std::is_nothrow_constructible_v<T, Args const&...>);

  /// Replaces the contents of the container with \p count copies of \p value.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \param begin  The start of the array data.
  /// \param size  On entry, the original size of the container. On exit, the new container size.
  /// \param count  The new size of the container.
  /// \param value  The value with which to initialize elements of the container.
  template <std::integral SizeType> static void assign(pbi begin, SizeType *size, std::size_t count, T const &value);

  /// Moves the elements in the range [\p from, \p end) so that they begin at \p to (which must be at or after
  /// \p from). Elements that land beyond \p end are move-constructed; the others are move-assigned.
  ///
  /// \param from  The start of the range of elements to be moved.
  /// \param end  The end of the range of elements to be moved. This must be the end of the container's
  ///   initialized elements.
  /// \param to  The new position of the first element.
  static void move_range(pbi from, pbi end, pbi to) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                                             std::is_nothrow_move_assignable_v<T>);

  /// Erases the element at \p pos.
  ///
  /// \param pos  The element to be erased.
  /// \param end  The end of the container's elements.
  /// \param size  The original size of the container.
  /// \returns The new size of the container.
  static std::size_t erase(pbi pos, pbi end, std::size_t size);

  /// Erases the elements in the range [\p first, \p last).
  ///
  /// \param first  The first of the range of elements to remove.
  /// \param last  The end of the range of elements to remove.
  /// \param end  The end of the container's elements.
  /// \param size  The original size of the container.
  /// \returns The new size of the container.
  static std::size_t erase(pbi first, pbi last, pbi end, std::size_t size);

  /// Inserts \p value before \p pos.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \param begin  The start of the array data.
  /// \param size  On entry, the original size of the container. On exit, the new container size.
  /// \param pos  Iterator before which the new element will be constructed.
  /// \param value  Element value to insert.
  /// \returns An iterator referring to the inserted element.
  template <std::integral SizeType>
  static pbi insert(pbi begin, SizeType *size, pbi pos, T &&value) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                                                            std::is_nothrow_move_assignable_v<T>);

  /// Inserts the elements of the range [\p first, \p last) before \p pos.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \tparam InputIterator  A type which satisfies std::input_iterator<>.
  /// \param begin  The start of the array data.
  /// \param size  On entry, the original size of the container. On exit, the new container size.
  /// \param capacity  The maximum number of elements that the container can hold. The container must have room
  ///   for every element of the range.
  /// \param pos  Iterator before which the new element will be constructed.
  /// \param first  The start of the range from which to copy the elements.
  /// \param last  The end of the range from which to copy the elements.
  /// \returns An iterator referring to the first inserted element, or \p pos if \p first == \p last.
  template <std::integral SizeType, std::input_iterator InputIterator>
  static pbi insert(pbi begin, SizeType* size, std::size_t capacity, pbi pos, InputIterator first, InputIterator last);

  /// Inserts \p count copies of \p value before \p pos.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \param data  The start of the array data.
  /// \param size  On entry, the original size of the container. On exit, the new container size.
  /// \param pos  Iterator before which the new element will be constructed.
  /// \param count The number of copies to insert.
  /// \param value  Element value to insert.
  /// \returns An iterator referring to the first inserted element, or \p pos if \p count is 0.
  template <std::integral SizeType>
  static pbi insert(pbi data, SizeType *size, pbi pos, SizeType count, T const &value);

  /// Constructs a new element in-place before \p pos.
  ///
  /// \tparam SizeType  The type of the array-vector size value.
  /// \tparam Args  The types of the arguments forwarded to the T constructor.
  /// \param end  The end of the array data.
  /// \param size  On entry, the original size of the container. On exit, the new container size.
  /// \param pos  Iterator before which the new elements will be constructed.
  /// \param args  Arguments forwarded to the T constructor.
  /// \returns An iterator referring to the new element.
  template <std::integral SizeType, typename... Args>
  static pbi emplace(pbi end, SizeType *size, pbi pos, Args &&...args);

  /// Throws std::out_of_range or, if exceptions are disabled, calls std::abort().
  [[noreturn]] static void raise_out_of_range() {
#ifdef __cpp_exceptions
    throw std::out_of_range{"peejay arrayvec"};
#else
    std::abort();
#endif
  }
};

// init
// ~~~~
template <typename T>
template <std::integral SizeType, std::input_iterator InputIterator>
void avbase<T>::init(pbi begin, SizeType* const size, [[maybe_unused]] std::size_t const capacity, InputIterator first,
                     InputIterator last) noexcept(std::is_nothrow_constructible_v<T, decltype(*first)>) {
  *size = 0;
  auto out = begin;
  auto const construct = [=, &out](auto const& t) {
    assert(static_cast<std::size_t>(*size) < capacity && "Range has more elements than the container can hold");
    std::construct_at(std::to_address(out), t);
    ++(*size);
    ++out;
  };

  if constexpr (std::is_nothrow_constructible_v<T, decltype(*first)>) {
    std::for_each(first, last, construct);
  } else {
    rollback<SizeType> undo{begin, size};
    std::for_each(first, last, construct);
    undo.release();
  }
}

template <typename T>
template <std::integral SizeType, typename... Args>
void avbase<T>::init(pbi begin, SizeType* const size, SizeType count,
                     Args const&... args) noexcept(std::is_nothrow_constructible_v<T, Args const&...>) {
  *size = 0;
  auto const construct = [size, &args...](auto &t) {
    std::construct_at(std::to_address(&t), args...);
    ++(*size);
  };
  if constexpr (std::is_nothrow_constructible_v<T, Args const&...>) {
    std::for_each(begin, begin + count, construct);
  } else {
    rollback<SizeType> undo{begin, size};
    for (auto it = begin, end = begin + count; it != end; ++it) {
      std::construct_at(std::to_address(it), args...);
      ++(*size);
    }
    undo.release();
  }
}

// operator assign
// ~~~~~~~~~~~~~~~
template <typename T>
template <bool IsMove, std::integral SizeType, typename SrcType>
void avbase<T>::operator_assign(
    T *const destp, SizeType *const destsize,
    std::pair<SrcType *, std::size_t> const &src) noexcept(IsMove ? std::is_nothrow_move_constructible_v<T> &&
                                                                        std::is_nothrow_move_assignable_v<T>
                                                                  : std::is_nothrow_copy_constructible_v<T> &&
                                                                        std::is_nothrow_copy_assignable_v<T>) {
  auto *src_ptr = src.first;
  auto *dest_ptr = destp;
  auto *const old_dest_end = destp + *destsize;

  // Step 1: where both source and destination arrays have constructed members
  // we can just use assignment.
  // [ Wierd () to avoid std::min() clashing with the MSVC min macros. ]
  auto *const uninit_end = dest_ptr + std::min(static_cast<std::size_t>(*destsize), src.second);
  for (; dest_ptr < uninit_end; ++src_ptr, ++dest_ptr) {
    if constexpr (IsMove) {
      *dest_ptr = std::move(*src_ptr);
    } else {
      *dest_ptr = *src_ptr;
    }
  }
  // Step 2: target memory does not contain constructed members.
  for (; dest_ptr < destp + src.second; ++src_ptr, ++dest_ptr) {
    if constexpr (IsMove) {
      std::construct_at(dest_ptr, std::move(*src_ptr));
    } else {
      std::construct_at(dest_ptr, *src_ptr);
    }
    ++(*destsize);
  }
  // Step 3: The 'other' array is shorter than this object so release any extra
  // members.
  for (; dest_ptr < old_dest_end; ++dest_ptr) {
    std::destroy_at(dest_ptr);
    --(*destsize);
  }
}

// clear
// ~~~~~
template <typename T>
template <std::integral SizeType>
void avbase<T>::clear(SizeType *const size, pbi const first, pbi const last) noexcept {
  auto n = SizeType{0};
  std::for_each(first, last, [&](auto &value) {
    std::destroy_at(&value);
    ++n;
  });
  *size -= n;
}

// resize
// ~~~~~~
template <typename T>
template <std::integral SizeType, typename... Args>
void avbase<T>::resize(pbi const begin, SizeType* const size, std::size_t const new_size,
                       Args const&... args) noexcept(std::is_nothrow_constructible_v<T, Args const&...>) {
  auto const end = begin + *size;
  auto const new_end = begin + new_size;
  if (new_size < *size) {
    avbase::clear(size, new_end, end);
    return;
  }
  auto it = end;
  auto const construct = [size, &it, new_end, &args...]() {
    for (; it != new_end; ++it) {
      std::construct_at(std::to_address(it), args...);
      (*size)++;
    }
  };
  if constexpr (std::is_nothrow_constructible_v<T, Args const&...>) {
    construct();
  } else {
    // strong exception guarantee means removing any objects that we
    // constructed.
    rollback<SizeType> undo{begin, size};
    construct();
    undo.release();
  }
}

// assign
// ~~~~~~
template <typename T>
template <std::integral SizeType>
void avbase<T>::assign(pbi begin, SizeType *const size, std::size_t count, T const &value) {
  auto const end_actual = begin + *size;
  auto const end_desired = begin + count;
  auto const end_inited = std::min(end_desired, end_actual);

  std::fill(begin, end_inited, value);
  if (end_desired < end_actual) {
    *size = static_cast<SizeType>(avbase::erase(end_desired, end_actual, end_actual, *size));
    return;
  }
  for (auto pos = end_actual; pos < end_desired; ++pos) {
    std::construct_at(std::to_address(pos), value);
    ++(*size);
  }
}

// move range
// ~~~~~~~~~~
template <typename T>
void avbase<T>::move_range(pbi const from, pbi const end,
                           pbi const to) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                                  std::is_nothrow_move_assignable_v<T>) {
  assert(end >= from && to >= from);
  auto const dist = to - from;  // how far to move.
  auto const new_end = end + dist;
  auto const num_to_move = end - from;
  auto const num_uninit = std::min(num_to_move, new_end - end);  // the number past the end.

  auto dest = new_end - num_uninit;
  for (auto src = end - num_uninit; src < end; ++src) {
    std::construct_at(std::to_address(dest), std::move(*src));
    ++dest;
  }
  std::move_backward(from, from + num_to_move - num_uninit, new_end - num_uninit);
}

// erase
// ~~~~~
template <typename T> std::size_t avbase<T>::erase(pbi const pos, pbi const end, std::size_t const size) {
  std::move(pos + 1, end, pos);
  std::destroy_at(&*(end - 1));
  return size - 1;
}

template <typename T>
std::size_t avbase<T>::erase(pbi const first, pbi const last, pbi const end, std::size_t const size) {
  assert(first <= last && last <= end);
  auto const delta = static_cast<std::size_t>(last - first);
  auto const new_end = std::move(first + delta, end, first);
  std::for_each(new_end, end, [](T &v) { std::destroy_at(&v); });
  return size - delta;
}

// insert
// ~~~~~~
template <typename T>
template <std::integral SizeType>
auto avbase<T>::insert(pbi const data, SizeType *const size, pbi const pos, SizeType const count, T const &value)
    -> pbi {
  static_assert(std::is_move_assignable_v<T>, "avbase::insert: type T must be move-assignable");

  assert(pos >= data && pos <= data + *size && "pos must lie within the allocated array");
  auto const to = pos + count;
  auto const current_end = data + *size;
  assert(current_end >= pos);
  assert(to >= pos);

  auto const new_end = current_end + (to - pos);
  auto const num_to_move = current_end - pos;
  auto const num_uninit = std::min(num_to_move, new_end - current_end);

  // Copy-construct into uninitialized elements.
  for (auto it = current_end; it < to; ++it) {
    std::construct_at(std::to_address(it), value);
    ++(*size);
  }
  // Move existing elements into uninitialized space.
  auto dest = new_end - num_uninit;
  for (auto src = current_end - num_uninit; src < current_end; ++src) {
    std::construct_at(std::to_address(dest), std::move(*src));
    ++dest;
    ++(*size);
  }
  // Move elements between the initialized elements.
  std::move_backward(pos, pos + num_to_move - num_uninit, new_end - num_uninit);
  // Copy into initialized elements.
  std::fill(pos, pos + count, value);
  return pos;
}

template <typename T>
template <std::integral SizeType>
auto avbase<T>::insert(pbi begin, SizeType *const size, pbi pos,
                       T &&value) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                           std::is_nothrow_move_assignable_v<T>) -> pbi {
  static_assert(std::is_move_assignable_v<T>, "avbase::insert: type T must be move-assignable");
  if (auto const end = begin + *size; pos == end) {
    std::construct_at(std::to_address(pos), std::move(value));
  } else {
    avbase<T>::move_range(pos, end, pos + 1);
    *pos = std::move(value);
  }
  ++(*size);
  return pos;
}

template <typename T>
template <std::integral SizeType, std::input_iterator InputIterator>
auto avbase<T>::insert(pbi const begin, SizeType* const size, [[maybe_unused]] std::size_t const capacity, pbi pos,
                       InputIterator first, InputIterator last) -> pbi {
  assert(pos >= begin && pos <= begin + *size && "pos must lie within the allocated array");
  pbi end = begin + *size;
  if (pos == end) {
    std::for_each(first, last, [=, &end](auto const& v) {
      assert(static_cast<std::size_t>(*size) < capacity && "Insert will overflow");
      std::construct_at(std::to_address(end), v);
      ++(*size);
      ++end;
    });
    return pos;
  }

  if constexpr (std::forward_iterator<InputIterator>) {
    // A forward iterator can be used with multi-pass algorithms such as this...
    auto const n = std::distance(first, last);
    assert(n >= 0 && static_cast<std::size_t>(n) <= capacity - static_cast<std::size_t>(*size) &&
           "Insert will overflow");
    // If all the new objects land on existing, initialized, elements we don't
    // need to worry about leaving the container in an invalid state if a ctor
    // throws.
    if (pos + n <= end) {
      details::avbase<T>::move_range(pos, end, pos + n);
      *size += static_cast<SizeType>(n);
      std::copy(first, last, pos);
      return pos;
    }

    // TODO(paul): Add an additional optimization path for random-access
    // iterators.
    // 1. Construct any objects in uninitialized space.
    // 2. Move objects from initialized to uninitialized space following the
    //    objects created in step 1.
    // 3. Construct objects in initialized space.
  }

  // A single-pass fallback algorithm for input iterators.
  auto r = pos;
  while (first != last) {
    assert(static_cast<std::size_t>(*size) < capacity && "Insert will overflow");
    avbase::insert(begin, size, pos, SizeType{1}, *first);
    ++first;
    ++pos;
  }
  return r;
}

template <typename T>
template <std::integral SizeType, typename... Args>
auto avbase<T>::emplace(pbi end, SizeType *const size, pbi pos, Args &&...args) -> pbi {
  if (pos == end) {
    std::construct_at(std::to_address(pos), std::forward<Args>(args)...);
  } else {
    if constexpr (std::is_nothrow_constructible_v<T, Args...>) {
      avbase::move_range(pos, end, pos + 1);
      // After destroying the object at 'pos', we can construct in-place.
      auto *const p = std::to_address(pos);
      std::destroy_at(p);
      std::construct_at(p, std::forward<Args>(args)...);
    } else {
      // Constructing the object might throw and the location is already
      // occupied by an element so we first make a temporary instance then
      // move-assign it to the required location.
      T new_element{std::forward<Args>(args)...};
      // Make space for the new element.
      avbase::move_range(pos, end, pos + 1);
      *pos = std::move(new_element);
    }
  }
  ++(*size);
  return pos;
}

}  // namespace details

//*                                     *
//*  __ _ _ _ _ _ __ _ _  ___ _____ __  *
//* / _` | '_| '_/ _` | || \ V / -_) _| *
//* \__,_|_| |_| \__,_|\_, |\_/\___\__| *
//*                    |__/             *
/// \brief A sequence container that encapsulates dynamic size arrays
///   within a fixed size container.
///
/// The elements of an arrayvec are stored within the body of the object
/// itself, in contrast to std::vector<> which maintains a heap-allocated
/// buffer to store its contents.
///
/// The elements are stored contiguously, which means that elements can be
/// accessed not only through iterators, but also using offsets to regular
/// pointers to elements. This means that a pointer to an element of an
/// arrayvec may be passed to any function that expects a pointer to an element
/// of an array.
///
/// The storage of the arrayvec is a fixed-size array contained within the body
/// of the object.
///
/// Most member functions offer the basic exception guarantee. Some functions
/// support the strong exception guarantee to leave the object in its
/// original state in the event of an exception being thrown.
///
/// \tparam T  The type of the elements.
/// \tparam Size  The maximum number of elements that the container can hold.
template <typename T, std::size_t Size> class arrayvec : public details::avbase<T> {
public:
  /// The type of an element in this container.
  using value_type = T;

  /// A reference to arrayvec::value_type.
  using reference = value_type &;
  /// A constant reference to arrayvec::value_type.
  using const_reference = value_type const &;
  /// A pointer to arrayvec::value_type.
  using pointer = value_type *;
  /// A pointer to constant arrayvec::value_type.
  using const_pointer = value_type const *;

  /// \brief An unsigned integer type which is sufficiently wide to hold a maximum
  /// value of \p Size.
  using size_type = uinteger_t<bits_required(Size)>;
  /// \brief A signed integer type which can represent the difference between the
  /// addresses of any two elements in the container.
  using difference_type = std::ptrdiff_t;

  /// A random-access and contiguous iterator to value_type.
  using iterator = pointer_based_iterator<value_type>;
  /// A random-access and contiguous iterator to const value_type.
  using const_iterator = pointer_based_iterator<value_type const>;
  /// std::reverse_iterator<iterator>
  using reverse_iterator = std::reverse_iterator<iterator>;
  /// std::reverse_iterator<const_iterator>
  using const_reverse_iterator = std::reverse_iterator<const_iterator>;

  /// Constructs the container with an initial size of 0.
  arrayvec() noexcept;
  /// \brief Constructs the container with the contents of the initializer list
  ///   \p init
  ///
  /// \param init  An initializer list with which to initialize the elements of
  ///   the container.
  arrayvec(std::initializer_list<T> init) : arrayvec(std::begin(init), std::end(init)) {}
  /// \brief Constructs the container with the contents of the range [\p first,
  ///   \p last).
  ///
  /// \tparam InputIterator  A type which satisfies std::input_iterator<>.
  /// \param first  The start of the range from which to copy the elements.
  /// \param last  The end of the range from which to copy the elements.
  template <std::input_iterator InputIterator>
  arrayvec(InputIterator first, InputIterator last) noexcept(std::is_nothrow_constructible_v<T, decltype(*first)>);

  /// \brief Constructs the container with \p count default-inserted instances
  ///   of T.
  /// \param count  The number of elements to be initialized. This must be less
  ///   than or equal to max_size().
  explicit arrayvec(size_type count);

  /// \brief Constructs the container with \p count copies of elements with
  ///   value \p value.
  ///
  /// \param count  The number of elements to be initialized. This must be less
  ///   than or equal to max_size().
  /// \param value  The value with which to initialize elements of the
  ///   container.
  arrayvec(size_type count, const_reference value);

  /// Copy constructor.
  /// \param other  The container to be copied.
  constexpr arrayvec(arrayvec const &other) noexcept requires(std::is_trivially_copyable_v<T>) = default;
  /// Copy constructor.
  /// \param other  The container to be copied.
  arrayvec(arrayvec const &other)
      noexcept(std::is_nothrow_copy_constructible_v<T>)
      requires(!std::is_trivially_copyable_v<T>)
    : arrayvec(std::begin(other), std::end(other)) {}
  /// Move constructor.
  /// \param other  The container to be moved.
  constexpr arrayvec(arrayvec &&other) noexcept requires(std::is_trivially_move_constructible_v<T>) = default;
  /// Move constructor. The elements of \p other are moved into the new container.
  /// \param other  The container to be moved.
  arrayvec(arrayvec &&other)
      noexcept(std::is_nothrow_move_constructible_v<T>)
      requires(!std::is_trivially_move_constructible_v<T>) {
    this->flood();
    auto* src = other.data();
    auto* const src_end = src + other.size();
    auto *dest = this->data();
    for (; src != src_end; ++src) {
      std::construct_at(std::to_address(dest), std::move(*src));
      ++dest;
      ++size_;
    }
  }

  /// Destructor.
  constexpr ~arrayvec() noexcept requires(std::is_trivially_destructible_v<T>) = default;
  /// Destructor. Destroys the container's elements.
  ~arrayvec() noexcept requires(!std::is_trivially_destructible_v<T>) {
    this->clear();
  }

  /// Replaces the contents of the container with copies of the elements of \p other.
  /// \tparam OtherSize  The capacity of \p other. Must not be greater than Size.
  /// \param other  The container whose elements are to be copied.
  /// \returns *this.
  template <std::size_t OtherSize>
    requires(OtherSize <= Size)
  arrayvec &operator=(arrayvec<T, OtherSize> const &other) noexcept(std::is_nothrow_copy_constructible_v<T> &&
                                                                    std::is_nothrow_copy_assignable_v<T>) {
    if constexpr (OtherSize == Size) {
      if (this == &other) {
        return *this;
      }
    }
    details::avbase<T>::template operator_assign<false>(
        this->data(), &size_, std::make_pair(other.data(), static_cast<std::size_t>(other.size())));
    assert(size_ <= this->max_size());
    return *this;
  }

  /// Replaces the contents of the container with the elements of \p other, which are moved.
  /// \tparam OtherSize  The capacity of \p other. Must not be greater than Size.
  /// \param other  The container whose elements are to be moved.
  /// \returns *this.
  template <std::size_t OtherSize>
    requires(OtherSize <= Size)
  arrayvec &operator=(arrayvec<T, OtherSize> &&other) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                                               std::is_nothrow_move_assignable_v<T>) {
    if constexpr (OtherSize == Size) {
      if (this == &other) {
        return *this;
      }
    }
    details::avbase<T>::template operator_assign<true>(
        this->data(), &size_, std::make_pair(other.data(), static_cast<std::size_t>(other.size())));
    assert(size_ <= this->max_size());
    return *this;
  }

  // clang-format off
  /// Copy assignment.
  /// \param other  The container to be copied.
  /// \returns *this.
  constexpr arrayvec &operator=(arrayvec const &other) noexcept requires(std::is_trivially_copyable_v<T>) = default;
  /// Move assignment.
  /// \param other  The container to be moved.
  /// \returns *this.
  constexpr arrayvec &operator=(arrayvec &&other) noexcept requires(std::is_trivially_move_assignable_v<T>) = default;
  // clang-format on

  /// Copy assignment.
  /// \param other  The container to be copied.
  /// \returns *this.
  arrayvec &operator=(arrayvec const &other) noexcept(std::is_nothrow_copy_constructible_v<T> &&
                                                      std::is_nothrow_copy_assignable_v<T>)
    requires(!std::is_trivially_copyable_v<T>)
  {
    if (&other != this) {
      this->operator= <Size>(other);
    }
    return *this;
  }

  /// Move assignment.
  /// \param other  The container to be moved.
  /// \returns *this.
  arrayvec &operator=(arrayvec &&other) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                                 std::is_nothrow_move_assignable_v<T>)
    requires(!std::is_trivially_move_assignable_v<T>)
  {
    if (&other != this) {
      this->operator= <Size>(std::move(other));
    }
    return *this;
  }

  /// Compares the contents of two containers for equality.
  /// \tparam RhsSize  The capacity of \p rhs.
  /// \param lhs  The first container to be compared.
  /// \param rhs  The second container to be compared.
  /// \returns True if the containers have the same number of elements and each element of \p lhs compares equal to
  ///   the corresponding element of \p rhs.
  template <std::size_t RhsSize>
  friend constexpr bool operator==(arrayvec const &lhs, arrayvec<T, RhsSize> const &rhs) {
    return lhs.size() == rhs.size() && std::equal(std::begin(lhs), std::end(lhs), std::begin(rhs));
  }

  /// Compares the contents of two containers. A shorter container is ordered before a longer one; containers of
  /// the same size are compared lexicographically.
  /// \tparam RhsSize  The capacity of \p rhs.
  /// \param lhs  The first container to be compared.
  /// \param rhs  The second container to be compared.
  /// \returns The ordering of \p lhs relative to \p rhs.
  template <std::size_t RhsSize>
  friend constexpr std::strong_ordering operator<=>(arrayvec const& lhs, arrayvec<T, RhsSize> const& rhs) {
    if (auto const cmp = lhs.size() <=> rhs.size(); cmp != std::strong_ordering::equal) {
      return cmp;
    }
    return std::lexicographical_compare_three_way(lhs.begin(), lhs.end(), rhs.begin(), rhs.end());
  }

  /// \name Element access
  ///@{

  /// Direct access to the underlying array.
  /// \returns A pointer to the first element of the underlying array.
  [[nodiscard]] constexpr T const* data() const noexcept { return reinterpret_cast<T const*>(data_.data()); }
  /// Direct access to the underlying array.
  /// \returns A pointer to the first element of the underlying array.
  [[nodiscard]] constexpr T* data() noexcept { return reinterpret_cast<T*>(data_.data()); }

  /// \brief Access the specified element.
  ///
  /// Returns a reference to the element at specified location \p n. No bounds
  /// checking is performed (other than by an assertion).
  ///
  /// \param n  Position of the element to return.
  /// \returns  A reference to the requested element.
  constexpr const_reference operator[](size_type n) const noexcept {
    assert(n < this->size() && "arrayvec index out of range");
    return *(this->data() + n);
  }
  /// \brief Access the specified element.
  ///
  /// Returns a reference to the element at specified location \p n. No bounds
  /// checking is performed (other than by an assertion).
  ///
  /// \param n  Position of the element to return.
  /// \returns  A reference to the requested element.
  constexpr reference operator[](size_type n) noexcept {
    assert(n < this->size() && "arrayvec index out of range");
    return *(this->data() + n);
  }

  /// \brief Returns a reference to the element at specified location \p pos,
  ///   with bounds checking.
  ///
  /// If pos is not within the range of the container, an exception of type
  /// std::out_of_range is thrown. If the code is compiled with exceptions
  /// disabled, std::abort() is called instead.
  ///
  /// \param pos  Position of the element to return.
  /// \returns  A reference to the requested element.
  reference at(size_type pos);
  /// \brief Returns a reference to the element at specified location \p pos,
  ///   with bounds checking.
  ///
  /// If pos is not within the range of the container, an exception of type
  /// std::out_of_range is thrown. If the code is compiled with exceptions
  /// disabled, std::abort() is called instead.
  ///
  /// \param pos  Position of the element to return.
  /// \returns  A reference to the requested element.
  [[nodiscard]] const_reference at(size_type pos) const;

  /// \brief Access the first element.
  ///
  /// The effect of calling front() on a zero-sized arrayvec is undefined.
  /// \returns A reference to the first element.
  [[nodiscard]] constexpr reference front() noexcept;
  /// \brief Access the first element.
  ///
  /// The effect of calling front() on a zero-sized arrayvec is undefined.
  /// \returns A reference to the first element.
  [[nodiscard]] constexpr const_reference front() const noexcept;
  /// \brief Access the last element.
  ///
  /// The effect of calling back() on a zero-sized arrayvec is undefined.
  /// \returns A reference to the last element.
  [[nodiscard]] constexpr reference back() noexcept;
  /// \brief Access the last element.
  ///
  /// The effect of calling back() on a zero-sized arrayvec is undefined.
  /// \returns A reference to the last element.
  [[nodiscard]] constexpr const_reference back() const noexcept;

  ///@}

  /// \name Capacity
  ///@{

  /// \returns The number of elements held by the container.
  [[nodiscard]] constexpr size_type size() const noexcept { return size_; }

  /// Checks whether the container is empty.
  /// \returns True if the container holds no elements, false otherwise.
  [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0U; }

  /// \returns The number of elements that can be held.
  [[nodiscard]] constexpr size_type capacity() const noexcept { return max_size(); }

  /// \returns The maximum number of elements the container is able to hold.
  [[nodiscard]] constexpr size_type max_size() const noexcept {
    assert(data_.size() == Size);
    return Size;
  }

  /// \brief Resizes the container to contain \p count elements.
  ///
  /// If the current size is greater than \p count, the container is reduced to
  /// its first \p count elements. If the current size is less than \p count,
  /// additional default-inserted elements are appended.
  ///
  /// If an exception is thrown, this function has no effect (strong exception
  /// guarantee).
  ///
  /// \param count  The new number of elements in the container. Must be less
  ///               than or equal to Size.
  void resize(size_type count);

  /// \brief Resizes the container to contain \p count elements.
  ///
  /// If the current size is greater than \p count, the container is reduced to
  /// its first \p count elements. If the current size is less than \p count,
  /// additional copies of \p value are appended.
  ///
  /// If an exception is thrown, this function has no effect (strong exception
  /// guarantee).
  ///
  /// \param count  The new number of elements in the container. Must be less
  ///               than or equal to Size.
  /// \param value  The value with which to initialize the new elements.
  void resize(size_type count, const_reference value);

  ///@}

  /// \name Iterators
  ///@{

  /// \brief Returns an iterator to the beginning of the container.
  ///
  /// If the arrayvec is empty, the returned iterator will be equal to end().
  /// \returns An iterator to the first element.
  [[nodiscard]] constexpr iterator begin() noexcept { return iterator{this->data()}; }
  /// \brief Returns an iterator to the beginning of the container.
  ///
  /// If the arrayvec is empty, the returned iterator will be equal to end().
  /// \returns An iterator to the first element.
  [[nodiscard]] constexpr const_iterator begin() const noexcept { return const_iterator{this->data()}; }
  /// \brief Returns an iterator to the beginning of the container.
  ///
  /// If the arrayvec is empty, the returned iterator will be equal to end().
  /// \returns An iterator to the first element.
  [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return const_iterator{this->data()}; }
  /// \returns A reverse iterator to the beginning of the container.
  [[nodiscard]] constexpr reverse_iterator rbegin() noexcept { return reverse_iterator{iterator{this->end()}}; }
  /// \returns A reverse iterator to the beginning of the container.
  [[nodiscard]] constexpr const_reverse_iterator rbegin() const noexcept { return rcbegin(); }
  /// \returns A reverse iterator to the beginning of the container.
  [[nodiscard]] constexpr const_reverse_iterator rcbegin() const noexcept {
    return const_reverse_iterator{this->end()};
  }

  /// \returns An iterator to the end of the container.
  [[nodiscard]] constexpr iterator end() noexcept { return iterator{this->begin() + size_}; }
  /// \returns An iterator to the end of the container.
  [[nodiscard]] constexpr const_iterator end() const noexcept { return cend(); }
  /// \returns An iterator to the end of the container.
  [[nodiscard]] constexpr const_iterator cend() const noexcept { return this->begin() + this->size(); }
  /// \returns A reverse iterator to the end of the container.
  [[nodiscard]] constexpr reverse_iterator rend() noexcept { return reverse_iterator{this->begin()}; }
  /// \returns A reverse iterator to the end of the container.
  [[nodiscard]] constexpr const_reverse_iterator rend() const noexcept { return rcend(); }
  /// \returns A reverse iterator to the end of the container.
  [[nodiscard]] constexpr const_reverse_iterator rcend() const noexcept {
    return const_reverse_iterator{this->begin()};
  }
  ///@}

  /// \name Modifiers
  ///@{

  /// \brief Removes all elements from the container.
  ///
  /// Invalidates any references, pointers, or iterators referring to contained
  /// elements. Any past-the-end iterators are also invalidated.
  void clear() noexcept;

  /// \brief Adds an element to the end of the container.
  ///
  /// The new element is initialized as a copy of \p value.
  ///
  /// If an exception is thrown, this function has no effect (strong exception
  /// guarantee).
  ///
  /// \param value  The value of the element to append.
  void push_back(const_reference value) noexcept(std::is_nothrow_copy_constructible_v<T>);
  /// \brief Adds an element to the end of the container.
  ///
  /// \p value is moved into the new element.
  ///
  /// If an exception is thrown, this function has no effect (strong exception
  /// guarantee).
  ///
  /// \param value  The value of the element to append.
  void push_back(T &&value) noexcept(std::is_nothrow_move_constructible_v<T>);
  /// \brief Appends a new element to the end of the container.
  ///
  /// The arguments \p args... are forwarded to the constructor as
  /// `std::forward<Args>(args)...`.
  ///
  /// If an exception is thrown, this function has no effect (strong exception
  /// guarantee).
  ///
  /// \param args   Arguments to forward to the constructor of the element.
  /// \returns  A reference to the new element.
  template <typename... Args> reference emplace_back(Args &&...args);

  /// \brief Appends a new element to the end of the container if there is room for it.
  ///
  /// If the container is full, this function has no effect and the arguments are not used. Otherwise, the
  /// arguments \p args... are forwarded to the constructor of the new element as
  /// `std::forward<Args>(args)...`.
  ///
  /// If an exception is thrown, this function has no effect (strong exception guarantee).
  ///
  /// \param args  Arguments to forward to the constructor of the element.
  /// \returns  A pointer to the new element, or nullptr if the container was full.
  template <typename... Args>
  pointer try_emplace_back(Args&&... args) noexcept(std::is_nothrow_constructible_v<T, Args...>);
  /// \brief Adds a copy of \p value to the end of the container if there is room for it.
  ///
  /// If the container is full, this function has no effect. If an exception is thrown, this function has no
  /// effect (strong exception guarantee).
  ///
  /// \param value  The value of the element to append.
  /// \returns  A pointer to the new element, or nullptr if the container was full.
  pointer try_push_back(const_reference value) noexcept(std::is_nothrow_copy_constructible_v<T>) {
    return this->try_emplace_back(value);
  }
  /// \brief Moves \p value into a new element at the end of the container if there is room for it.
  ///
  /// If the container is full, this function has no effect and \p value is not moved from. If an exception is
  /// thrown, this function has no effect (strong exception guarantee).
  ///
  /// \param value  The value of the element to append.
  /// \returns  A pointer to the new element, or nullptr if the container was full.
  pointer try_push_back(T&& value) noexcept(std::is_nothrow_move_constructible_v<T>) {
    return this->try_emplace_back(std::move(value));
  }

  /// \brief Replaces the contents with \p count copies of value \p value.
  ///
  /// \param count The new size of the container.
  /// \param value The value with which to initialize elements of the container.
  void assign(size_type count, const_reference value);
  /// \brief Replaces the contents with copies of those in the range [\p first,
  ///   \p last).
  ///
  /// The behavior is undefined if either argument is an iterator into *this.
  ///
  /// \tparam InputIterator  An iterator which will produce the elements to be
  ///   inserted. Must meet the requirements of LegacyInputIterator.
  /// \param first  The first of the range from which elements are to be copied.
  /// \param last  The end of the range from which elements are to be copied.
  template <std::input_iterator InputIterator> void assign(InputIterator first, InputIterator last);
  /// \brief Replaces the contents with the elements from the initializer
  ///   list \p ilist
  ///
  /// \param ilist Initializer list from which elements are to be copied.
  void assign(std::initializer_list<T> ilist) { this->assign(std::begin(ilist), std::end(ilist)); }

  /// \brief Removes the last element of the container.
  ///
  /// Calling pop_back() on an empty container results in undefined behavior.
  /// Iterators and references to the last element, as well as the end()
  /// iterator, are invalidated.
  void pop_back() {
    assert(size_ > 0U && "Attempt to use pop_back() with an empty container");
    --size_;
    std::destroy_at(std::to_address(this->end()));
  }

  /// \brief Inserts \p value before \p pos.
  ///
  /// \param pos  Iterator before which the new element will be constructed.
  /// \param value  Element value to insert.
  /// \returns  An iterator pointing to the new element.
  iterator insert(const_iterator pos, const_reference value);
  /// \brief Inserts \p value before \p pos.
  ///
  /// \param pos  Iterator before which the new element will be constructed.
  /// \param value  Element value to insert.
  /// \returns  An iterator pointing to the new element.
  iterator insert(const_iterator pos,
                  T &&value) noexcept(std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>);

  /// \brief Inserts \p count copies of \p value before \p pos.
  ///
  /// \param pos  Iterator before which the new elements will be constructed.
  /// \param count  The number of copies to be inserted.
  /// \param value  Element value to insert.
  /// \returns  An iterator pointing to the first of the new elements or \p pos
  ///   if \p count == 0.
  iterator insert(const_iterator pos, size_type count, const_reference value);
  /// \brief Inserts elements from range [\p first, \p last) before \p pos.
  ///
  /// \param pos  Iterator before which the new element will be constructed.
  /// \param first  The beginning of the range of elements to be inserted.
  ///   Cannot be an iterator into the container for which insert() is called.
  /// \param last  The end of the range of elements to be inserted. Cannot
  ///   be an iterator into the container for which insert() is called.
  /// \returns  Iterator pointing to the first element inserted, or \p pos
  ///   if \p first == \p last.
  template <std::input_iterator InputIterator>
  iterator insert(const_iterator pos, InputIterator first, InputIterator last);
  /// \brief Inserts elements from the initializer list \p ilist before \p pos.
  ///
  /// \param pos  The Iterator before which the new elements will be constructed.
  /// \param ilist  An initializer list from which to insert the values.
  /// \returns  An iterator pointing to the first element inserted, or \p pos
  ///   if \p ilist is empty.
  iterator insert(const_iterator pos, std::initializer_list<T> ilist) {
    return insert(pos, std::begin(ilist), std::end(ilist));
  }

  /// \brief Inserts a new element into the container directly before \p pos.
  ///
  /// \param pos  Iterator before which the new element will be constructed.
  /// \param args Arguments to be forwarded to the element's constructor.
  /// \returns  An iterator pointing to the emplaced element.
  template <typename... Args> iterator emplace(const_iterator pos, Args &&...args);

  /// \brief Erases the specified element from the container.
  ///
  /// Invalidates iterators and references at or after the point of the erase,
  /// including the end() iterator.
  ///
  /// \param pos  Iterator to the element to remove.
  /// \returns  Iterator following the last removed element. If \p pos refers
  ///   to the last element, then the end() iterator is returned.
  iterator erase(const_iterator pos);
  /// \brief Erases the elements in the range [\p first, \p last).
  ///
  /// Invalidates iterators and references at or after the point of the erase,
  /// including the end() iterator.
  ///
  /// \param first  The first of the range of elements to remove.
  /// \param last  The end of the range of elements to remove.
  /// \returns Iterator following the last removed element. If \p last == end()
  ///   prior to removal, then the updated end() iterator is returned. If
  ///   [\p first, \p last) is an empty range, then \p last is returned.
  iterator erase(const_iterator first, const_iterator last);

  ///@}

private:
  /// In debug builds, fills the unused storage of the container with a recognizable bit pattern.
  void flood() noexcept {
#ifndef NDEBUG
    T *const p = this->data();
    std::fill(reinterpret_cast<std::byte*>(p + this->size()), reinterpret_cast<std::byte*>(p + this->max_size()),
              std::byte{0xFF});
#endif
  }

  /// Resizes the container to contain \p count elements. Any new elements are constructed from \p args.
  /// \tparam Args  The types of the arguments passed to the T constructor.
  /// \param count  The new number of elements in the container. Must be less than or equal to Size.
  /// \param args  Arguments passed to the T constructor for each new element.
  template <typename... Args> void resize_impl(size_type count, Args const&... args);

  /// Converts the const-iterator \p pos, which must be an iterator reference
  /// to this container, to a non-const iterator referencing the same element.
  ///
  /// \param pos A const_iterator instance to be converted.
  /// \returns  A non-const iterator referencing the same element as \p pos.
  constexpr iterator to_non_const_iterator(const_iterator pos) noexcept;

  /// The number of elements held by the container. This may be less than Size.
  size_type size_ = 0;
  static_assert(std::numeric_limits<size_type>::max() >= Size);

  /// Uninitialized storage for a single element.
  struct aligned_storage {
    /// The bytes of the element.
    alignas(T) std::byte v[sizeof(T)];
  };
  /// Storage for the container's elements.
  std::array<aligned_storage, Size> data_;
};

// (ctor)
// ~~~~~~
template <typename T, std::size_t Size> arrayvec<T, Size>::arrayvec() noexcept {
  this->flood();
}

template <typename T, std::size_t Size>
template <std::input_iterator InputIterator>
arrayvec<T, Size>::arrayvec(InputIterator first,
                            InputIterator last) noexcept(std::is_nothrow_constructible_v<T, decltype(*first)>) {
  this->flood();
  details::avbase<T>::init(this->begin(), &size_, Size, first, last);
}

template <typename T, std::size_t Size> arrayvec<T, Size>::arrayvec(size_type count) {
  this->flood();
  assert(count <= Size);
  details::avbase<T>::init(this->begin(), &size_, count);
}

template <typename T, std::size_t Size> arrayvec<T, Size>::arrayvec(size_type count, const_reference value) {
  this->flood();
  assert(count <= Size);
  details::avbase<T>::init(this->begin(), &size_, count, value);
}

// at
// ~~
template <typename T, std::size_t Size> auto arrayvec<T, Size>::at(size_type pos) -> reference {
  if (pos >= this->size()) {
    details::avbase<T>::raise_out_of_range();
  }
  return (*this)[pos];
}
template <typename T, std::size_t Size> auto arrayvec<T, Size>::at(size_type pos) const -> const_reference {
  if (pos >= this->size()) {
    details::avbase<T>::raise_out_of_range();
  }
  return (*this)[pos];
}

// front
// ~~~~~
template <typename T, std::size_t Size> constexpr auto arrayvec<T, Size>::front() noexcept -> reference {
  assert(size_ > 0);
  return *this->data();
}
template <typename T, std::size_t Size> constexpr auto arrayvec<T, Size>::front() const noexcept -> const_reference {
  assert(size_ > 0);
  return *this->data();
}

// back
// ~~~~
template <typename T, std::size_t Size> constexpr auto arrayvec<T, Size>::back() noexcept -> reference {
  assert(this->size() > 0U);
  return *(this->end() - 1);
}
template <typename T, std::size_t Size> constexpr auto arrayvec<T, Size>::back() const noexcept -> const_reference {
  assert(this->size() > 0U);
  return *(this->end() - 1);
}

// to non const iterator
// ~~~~~~~~~~~~~~~~~~~~~
template <typename T, std::size_t Size>
constexpr auto arrayvec<T, Size>::to_non_const_iterator(const_iterator pos) noexcept -> iterator {
  assert(pos >= this->begin() && pos <= this->end() && "Iterator argument is out of range");
  auto const b = this->begin();
  return iterator{b + (pos - b)};
}

// clear
// ~~~~~
template <typename T, std::size_t Size> void arrayvec<T, Size>::clear() noexcept {
  details::avbase<T>::clear(&size_, this->begin(), this->end());
}

// resize
// ~~~~~~
template <typename T, std::size_t Size>
template <typename... Args>
void arrayvec<T, Size>::resize_impl(size_type count, Args const&... args) {
  assert(count <= this->max_size());
  details::avbase<T>::resize(this->begin(), &size_, std::min(count, this->max_size()), args...);
}

template <typename T, std::size_t Size> void arrayvec<T, Size>::resize(size_type count) {
  return this->resize_impl(count);
}

template <typename T, std::size_t Size> void arrayvec<T, Size>::resize(size_type count, const_reference value) {
  return this->resize_impl(count, value);
}

// push back
// ~~~~~~~~~
template <typename T, std::size_t Size>
void arrayvec<T, Size>::push_back(const_reference value) noexcept(std::is_nothrow_copy_constructible_v<T>) {
  assert(this->size() < this->max_size());
  std::construct_at(std::to_address(this->end()), value);
  ++size_;
}

template <typename T, std::size_t Size>
void arrayvec<T, Size>::push_back(T &&value) noexcept(std::is_nothrow_move_constructible_v<T>) {
  assert(this->size() < this->max_size());
  std::construct_at(std::to_address(this->end()), std::move(value));
  ++size_;
}

// emplace back
// ~~~~~~~~~~~~
template <typename T, std::size_t Size>
template <typename... Args>
auto arrayvec<T, Size>::emplace_back(Args &&...args) -> reference {
  assert(this->size() < this->max_size());
  auto pos = this->end();
  std::construct_at(std::to_address(pos), std::forward<Args>(args)...);
  ++size_;
  return *pos;
}

// try emplace back
// ~~~~~~~~~~~~~~~~
template <typename T, std::size_t Size>
template <typename... Args>
auto arrayvec<T, Size>::try_emplace_back(Args&&... args) noexcept(std::is_nothrow_constructible_v<T, Args...>)
    -> pointer {
  if (this->size() >= this->max_size()) {
    return nullptr;
  }
  auto* const result = std::construct_at(std::to_address(this->end()), std::forward<Args>(args)...);
  ++size_;
  return result;
}

// assign
// ~~~~~~
template <typename T, std::size_t Size> void arrayvec<T, Size>::assign(size_type count, const_reference value) {
  assert(count <= this->max_size());
  details::avbase<T>::assign(this->begin(), &size_, count, value);
}

template <typename T, std::size_t Size>
template <std::input_iterator InputIterator>
void arrayvec<T, Size>::assign(InputIterator first, InputIterator last) {
  // TODO(paul): this would be better done in a single pass.
  this->clear();
  this->insert(this->end(), first, last);
}

// erase
// ~~~~~
template <typename T, std::size_t Size> auto arrayvec<T, Size>::erase(const_iterator pos) -> iterator {
  assert(pos >= this->begin() && pos < this->cend() && "erase() iterator pos is invalid");
  auto const p = this->to_non_const_iterator(pos);
  size_ = static_cast<size_type>(details::avbase<T>::erase(p, this->end(), size_));
  this->flood();
  return p;
}

template <typename T, std::size_t Size>
auto arrayvec<T, Size>::erase(const_iterator first, const_iterator last) -> iterator {
  assert(first >= this->begin() && first <= last && last <= this->cend() && "Iterator range to erase() is invalid");
  auto const f = this->to_non_const_iterator(first);
  size_ = static_cast<size_type>(details::avbase<T>::erase(f, this->to_non_const_iterator(last), this->end(), size_));
  this->flood();
  return f;
}

// insert
// ~~~~~~
template <typename T, std::size_t Size>
auto arrayvec<T, Size>::insert(const_iterator const pos, size_type const count, const_reference value) -> iterator {
  assert(this->size() + count <= this->max_size() && "Insert will overflow");
  return details::avbase<T>::insert(this->begin(), &size_, this->to_non_const_iterator(pos), count, value);
}

template <typename T, std::size_t Size>
auto arrayvec<T, Size>::insert(const_iterator pos, const_reference value) -> iterator {
  assert(this->size() < this->max_size() && "Insert will overflow");
  assert(pos >= this->begin() && pos <= this->end() && "Insert position is invalid");
  if (auto const e = this->end(); pos == e) {
    this->push_back(value);  // Fast path for appending an element.
    return e;
  }
  return this->insert(pos, size_type{1}, value);
}

template <typename T, std::size_t Size>
auto arrayvec<T, Size>::insert(const_iterator pos, T &&value) noexcept(std::is_nothrow_move_constructible_v<T> &&
                                                                       std::is_nothrow_move_assignable_v<T>)
    -> iterator {
  assert(this->size() < this->max_size() && "Insert will cause overflow");
  assert(pos >= this->begin() && pos <= this->end() && "Insert position is invalid");
  static_assert(std::is_move_constructible_v<T>, "T must be move-constructible");
  return details::avbase<T>::insert(this->begin(), &size_, this->to_non_const_iterator(pos), std::move(value));
}

template <typename T, std::size_t Size>
template <std::input_iterator InputIterator>
auto arrayvec<T, Size>::insert(const_iterator pos, InputIterator first, InputIterator last) -> iterator {
  assert(pos >= this->begin() && pos <= this->end() && "Insert position is invalid");
  return details::avbase<T>::insert(this->begin(), &size_, Size, this->to_non_const_iterator(pos), first, last);
}

// emplace
// ~~~~~~~
template <typename T, std::size_t Size>
template <typename... Args>
auto arrayvec<T, Size>::emplace(const_iterator pos, Args &&...args) -> iterator {
  assert(this->size() < this->max_size() && "Cannot emplace(), container is full");
  assert(pos >= this->begin() && pos <= this->end() && "Insert position is invalid");
  return details::avbase<T>::emplace(this->end(), &size_, this->to_non_const_iterator(pos),
                                     std::forward<Args>(args)...);
}

}  // end namespace peejay

#endif  // PEEJAY_DETAILS_ARRAYVEC_HPP
