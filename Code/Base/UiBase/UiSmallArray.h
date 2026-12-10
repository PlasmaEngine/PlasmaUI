// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <new>

/// \brief A growable array that keeps its first N elements inside itself, and moves to the heap (PLUI_ALLOC) beyond
/// that. For short lists built every frame, such as clip stacks and scratch buffers, which then never allocate.
///
/// It offers the members of plUiArray with the standard library's meaning. Growing, inserting and erasing invalidate
/// pointers and iterators, as with std::vector, and moving an array that still uses its inline storage moves the
/// elements one by one.
template <typename T, std::uint32_t N>
class plUiSmallArray
{
  static_assert(N > 0, "plUiSmallArray needs room for at least one element; use plUiArray otherwise.");

public:
  using value_type = T;
  using size_type = std::size_t;
  using iterator = T*;
  using const_iterator = const T*;

  plUiSmallArray() = default;

  plUiSmallArray(std::initializer_list<T> init)
  {
    reserve(init.size());
    for (const T& v : init)
      push_back(v);
  }

  plUiSmallArray(const plUiSmallArray& other)
  {
    reserve(other.m_uiSize);
    std::uninitialized_copy(other.begin(), other.end(), m_pData);
    m_uiSize = other.m_uiSize;
  }

  plUiSmallArray(plUiSmallArray&& other) noexcept { MoveFrom(other); }

  ~plUiSmallArray()
  {
    clear();
    FreeHeap();
  }

  plUiSmallArray& operator=(const plUiSmallArray& other)
  {
    if (this != &other)
    {
      clear();
      reserve(other.m_uiSize);
      std::uninitialized_copy(other.begin(), other.end(), m_pData);
      m_uiSize = other.m_uiSize;
    }
    return *this;
  }

  plUiSmallArray& operator=(plUiSmallArray&& other) noexcept
  {
    if (this != &other)
    {
      clear();
      FreeHeap();
      MoveFrom(other);
    }
    return *this;
  }

  // --- Size ---

  size_type size() const { return m_uiSize; }
  bool empty() const { return m_uiSize == 0; }
  size_type capacity() const { return m_uiCapacity; }

  /// Whether the elements are still in the inline storage.
  bool IsInline() const { return m_pData == InlineData(); }

  void reserve(size_type uiCapacity)
  {
    if (uiCapacity <= m_uiCapacity)
      return;

    T* pNew = static_cast<T*>(PLUI_ALLOC(uiCapacity * sizeof(T), alignof(T)));
    if (pNew == nullptr)
      plUiOutOfMemory(uiCapacity * sizeof(T));
    std::uninitialized_move(m_pData, m_pData + m_uiSize, pNew);
    std::destroy(m_pData, m_pData + m_uiSize);
    FreeHeap();
    m_pData = pNew;
    m_uiCapacity = uiCapacity;
  }

  void resize(size_type uiSize)
  {
    if (uiSize < m_uiSize)
      std::destroy(m_pData + uiSize, m_pData + m_uiSize);
    else if (uiSize > m_uiSize)
    {
      Grow(uiSize);
      std::uninitialized_value_construct(m_pData + m_uiSize, m_pData + uiSize);
    }
    m_uiSize = uiSize;
  }

  void resize(size_type uiSize, const T& value)
  {
    if (uiSize < m_uiSize)
      std::destroy(m_pData + uiSize, m_pData + m_uiSize);
    else if (uiSize > m_uiSize)
    {
      Grow(uiSize);
      std::uninitialized_fill(m_pData + m_uiSize, m_pData + uiSize, value);
    }
    m_uiSize = uiSize;
  }

  /// Destroys the elements and keeps the storage.
  void clear()
  {
    std::destroy(m_pData, m_pData + m_uiSize);
    m_uiSize = 0;
  }

  // --- Access ---

  T* data() { return m_pData; }
  const T* data() const { return m_pData; }

  T& operator[](size_type i)
  {
    PLUI_ASSERT(i < m_uiSize, "index out of range");
    return m_pData[i];
  }
  const T& operator[](size_type i) const
  {
    PLUI_ASSERT(i < m_uiSize, "index out of range");
    return m_pData[i];
  }

  T& front() { return (*this)[0]; }
  const T& front() const { return (*this)[0]; }
  T& back() { return (*this)[m_uiSize - 1]; }
  const T& back() const { return (*this)[m_uiSize - 1]; }

  iterator begin() { return m_pData; }
  iterator end() { return m_pData + m_uiSize; }
  const_iterator begin() const { return m_pData; }
  const_iterator end() const { return m_pData + m_uiSize; }

  // --- Changes ---

  void push_back(const T& value) { emplace_back(value); }
  void push_back(T&& value) { emplace_back(std::move(value)); }

  template <typename... Args>
  T& emplace_back(Args&&... args)
  {
    if (m_uiSize == m_uiCapacity)
    {
      // value may live in this array, so it is built before the storage moves.
      T tmp(std::forward<Args>(args)...);
      Grow(m_uiSize + 1);
      T* p = std::construct_at(m_pData + m_uiSize, std::move(tmp));
      ++m_uiSize;
      return *p;
    }
    T* p = std::construct_at(m_pData + m_uiSize, std::forward<Args>(args)...);
    ++m_uiSize;
    return *p;
  }

  void pop_back()
  {
    PLUI_ASSERT(m_uiSize > 0, "pop_back on an empty array");
    --m_uiSize;
    std::destroy_at(m_pData + m_uiSize);
  }

  iterator insert(const_iterator pos, const T& value)
  {
    const size_type uiIndex = static_cast<size_type>(pos - m_pData);
    PLUI_ASSERT(uiIndex <= m_uiSize, "insert position out of range");
    T tmp(value);
    emplace_back(std::move(tmp));
    std::rotate(m_pData + uiIndex, m_pData + m_uiSize - 1, m_pData + m_uiSize);
    return m_pData + uiIndex;
  }

  template <typename It>
  iterator insert(const_iterator pos, It first, It last)
  {
    const size_type uiIndex = static_cast<size_type>(pos - m_pData);
    PLUI_ASSERT(uiIndex <= m_uiSize, "insert position out of range");
    const size_type uiOldSize = m_uiSize;
    for (; first != last; ++first)
      emplace_back(*first);
    std::rotate(m_pData + uiIndex, m_pData + uiOldSize, m_pData + m_uiSize);
    return m_pData + uiIndex;
  }

  iterator erase(const_iterator pos) { return erase(pos, pos + 1); }

  iterator erase(const_iterator first, const_iterator last)
  {
    const size_type uiFirst = static_cast<size_type>(first - m_pData);
    const size_type uiLast = static_cast<size_type>(last - m_pData);
    PLUI_ASSERT(uiFirst <= uiLast && uiLast <= m_uiSize, "erase range out of range");
    std::move(m_pData + uiLast, m_pData + m_uiSize, m_pData + uiFirst);
    const size_type uiNewSize = m_uiSize - (uiLast - uiFirst);
    std::destroy(m_pData + uiNewSize, m_pData + m_uiSize);
    m_uiSize = uiNewSize;
    return m_pData + uiFirst;
  }

  operator plUiSpan<T>() { return plUiSpan<T>(m_pData, m_uiSize); }
  operator plUiSpan<const T>() const { return plUiSpan<const T>(m_pData, m_uiSize); }

private:
  T* InlineData() { return reinterpret_cast<T*>(m_Inline); }
  const T* InlineData() const { return reinterpret_cast<const T*>(m_Inline); }

  void Grow(size_type uiMin)
  {
    if (uiMin > m_uiCapacity)
      reserve(uiMin > m_uiCapacity * 2 ? uiMin : m_uiCapacity * 2);
  }

  void FreeHeap()
  {
    if (!IsInline())
    {
      PLUI_FREE(m_pData);
      m_pData = InlineData();
      m_uiCapacity = N;
    }
  }

  void MoveFrom(plUiSmallArray& other)
  {
    if (other.IsInline())
    {
      std::uninitialized_move(other.m_pData, other.m_pData + other.m_uiSize, m_pData);
      m_uiSize = other.m_uiSize;
      other.clear();
      return;
    }
    // Take the other array's heap storage.
    m_pData = other.m_pData;
    m_uiSize = other.m_uiSize;
    m_uiCapacity = other.m_uiCapacity;
    other.m_pData = other.InlineData();
    other.m_uiSize = 0;
    other.m_uiCapacity = N;
  }

  alignas(T) unsigned char m_Inline[sizeof(T) * N];
  T* m_pData = InlineData();
  size_type m_uiSize = 0;
  size_type m_uiCapacity = N;
};
