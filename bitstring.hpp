#pragma once

// Copyright 2026 Can Joshua Lehmann
// 
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
// 
//     http://www.apache.org/licenses/LICENSE-2.0
// 
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <inttypes.h>
#include <assert.h>
#include <sstream>
#include <optional>
#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#define always_inline inline __attribute__((always_inline))

namespace bitstring {
  inline int64_t sign_extend(uint64_t value, size_t width) {
    if (width >= 64) {
      return (int64_t) value;
    }
    if (width == 0) {
      return 0;
    }
    uint64_t sign_bit = uint64_t(1) << (width - 1);
    return (int64_t) ((value ^ sign_bit) - sign_bit);
  }

  using Limb = uint64_t;
  static constexpr size_t LIMB_WIDTH = sizeof(Limb) * 8;

  always_inline Limb mask_lo(size_t width) {
    if (width >= LIMB_WIDTH) {
      return ~(Limb)0;
    } else {
      return ((Limb)1 << (Limb)width) - 1;
    }
  }

  always_inline Limb mask_between(size_t lower, size_t upper) {
    if (lower != 0) {
      return mask_lo(upper) & ~mask_lo(lower);
    } else {
      return mask_lo(upper);
    }
  }

  always_inline Limb shl(Limb self, Limb lo, size_t inner_count) {
    if (inner_count == 0) {
      return self;
    } else {
      return (self << inner_count) | (lo >> (LIMB_WIDTH - inner_count));
    }
  }

  always_inline Limb shr(Limb hi, Limb self, size_t inner_count) {
    if (inner_count == 0) {
      return self;
    } else {
      return (self >> inner_count) | (hi << (LIMB_WIDTH - inner_count));
    }
  }

  always_inline size_t limbs_for_width(size_t width) {
    return (width + LIMB_WIDTH - 1) / LIMB_WIDTH;
  }

  class BitString2;
  class BitStringView2;

  template <class Self>
  class BitStringBase2 {
  private:
    template <class> friend class BitStringBase2;

    always_inline const Limb* data() const { return static_cast<const Self*>(this)->data(); }
    always_inline Limb* data() { return static_cast<Self*>(this)->data(); }

    always_inline Limb masked_limb_with(size_t index, bool upper) const {
      if (index < limbs()) {
        if (index + 1 == limbs()) {
          Limb limb = data()[index] & upper_mask();
          return upper ? limb | ~upper_mask() : limb;
        } else {
          return data()[index];
        }
      } else {
        return upper ? ~(Limb)0 : 0;
      }
    }
  public:
    BitStringBase2() {}

    always_inline size_t width() const { return static_cast<const Self*>(this)->width(); }
    always_inline size_t limbs() const { return limbs_for_width(width()); }

    always_inline Limb upper_mask() const {
      size_t n = width() % LIMB_WIDTH;
      if (n == 0) {
        return ~(Limb)0;
      } else {
        return ((Limb)1 << n) - 1;
      }
    }

    template <class OtherSelf>
    always_inline void copy_from(const BitStringBase2<OtherSelf>& other) {
      assert(width() == other.width());
      std::copy(other.data(), other.data() + limbs(), data());
    }

    template <class OtherSelf>
    bool operator==(const BitStringBase2<OtherSelf>& other) const {
      if (width() != other.width()) {
        return false;
      }
      if (limbs() > 0) {
        for (size_t it = 0; it + 1 < limbs(); it++) {
          if (data()[it] != other.data()[it]) {
            return false;
          }
        }
        if ((data()[limbs() - 1] & upper_mask()) != (other.data()[limbs() - 1] & other.upper_mask())) {
          return false;
        }
      }
      return true;
    }

    template <class OtherSelf>
    bool operator!=(const BitStringBase2<OtherSelf>& other) const {
      return !(*this == other);
    }

    bool at(size_t index) const {
      assert(index < width());
      return (data()[index / LIMB_WIDTH] >> (index % LIMB_WIDTH)) & 1;
    }

    bool intersects(const BitStringBase2& other) const {
      assert(width() == other.width());
      if (limbs() > 0) {
        for (size_t it = 0; it + 1 < limbs(); it++) {
          if ((data()[it] & other.data()[it]) != 0) {
            return true;
          }
        }
        if ((data()[limbs() - 1] & other.data()[limbs() - 1] & upper_mask()) != 0) {
          return true;
        }
      }
      return false;
    }

    bool is_fully(bool value) const {
      if (limbs() > 0) {
        Limb expected = value ? ~(Limb)0 : 0;
        for (size_t it = 0; it + 1 < limbs(); it++) {
          if (data()[it] != expected) {
            return false;
          }
        }
        if ((data()[limbs() - 1] & upper_mask()) != (expected & upper_mask())) {
          return false;
        }
      }
      return true;
    }

    void set(size_t index, bool value) {
      assert(index < width());
      if (value) {
        data()[index / LIMB_WIDTH] |= ((Limb)1 << (index % LIMB_WIDTH));
      } else {
        data()[index / LIMB_WIDTH] &= ~((Limb)1 << (index % LIMB_WIDTH));
      }
    }

    void fill(bool value) {
      for (size_t it = 0; it < limbs(); it++) {
        data()[it] = value ? ~(Limb)0 : 0;
      }
    }

    void set(size_t offset, size_t width, bool value) {
      assert(offset + width <= this->width());
      if (width == 0) {
        return;
      }
      for (size_t it = offset / LIMB_WIDTH; it <= (offset + width - 1) / LIMB_WIDTH; it++) {
        size_t limb_offset = it * LIMB_WIDTH;
        size_t limb_width = std::min(LIMB_WIDTH, offset + width - limb_offset);
        Limb mask = mask_between(offset > limb_offset ? offset - limb_offset : 0, limb_width);
        if (value) {
          data()[it] |= mask;
        } else {
          data()[it] &= ~mask;
        }
      }
    }

    // other must not be a view that overlaps the overwritten bits
    template <class OtherSelf>
    void set(size_t offset, const BitStringBase2<OtherSelf>& other) {
      assert(offset + other.width() <= width());
      size_t inner_offset = offset % LIMB_WIDTH;
      size_t outer_offset = offset / LIMB_WIDTH;
      for (size_t it = 0; it < other.limbs(); it++) {
        Limb limb = other.masked_limb_with(it, false);
        Limb mask = mask_lo(other.width() - it * LIMB_WIDTH);
        Limb* target = data() + outer_offset + it;
        target[0] = (target[0] & ~(mask << inner_offset)) | (limb << inner_offset);
        if (Limb hi_mask = bitstring::shl(0, mask, inner_offset)) {
          target[1] = (target[1] & ~hi_mask) | bitstring::shl(0, limb, inner_offset);
        }
      }
    }

    bool any(size_t offset, size_t width) const {
      assert(offset + width <= this->width());
      if (width == 0) {
        return false;
      }
      for (size_t it = offset / LIMB_WIDTH; it <= (offset + width - 1) / LIMB_WIDTH; it++) {
        size_t limb_offset = it * LIMB_WIDTH;
        size_t limb_width = std::min(LIMB_WIDTH, offset + width - limb_offset);
        Limb mask = mask_between(offset > limb_offset ? offset - limb_offset : 0, limb_width);
        if (data()[it] & mask) {
          return true;
        }
      }
      return false;
    }

    bool any() const {
      return !is_fully(false);
    }

    bool or_inplace(const BitStringBase2& other) {
      assert(width() == other.width());
      bool changed = false;
      if (limbs() > 0) {
        for (size_t it = 0; it + 1 < limbs(); it++) {
          Limb res = data()[it] | other.data()[it];
          changed |= res != data()[it];
          data()[it] = res;
        }
        Limb res = data()[limbs() - 1] | (other.data()[limbs() - 1] & other.upper_mask());
        changed |= res != data()[limbs() - 1];
        data()[limbs() - 1] = res;
      }
      return changed;
    }

    always_inline Self& operator|=(const BitStringBase2& other) {
      or_inplace(other);
      return *static_cast<Self*>(this);
    }

    template <class T>
    std::optional<T> as_u_opt() const {
      _Static_assert(sizeof(T) <= sizeof(Limb));
      if (limbs() == 1) {
        if (data()[0] & upper_mask() & ~mask_lo(sizeof(T) * 8)) {
          return std::nullopt;
        }
        return (T) (data()[0] & upper_mask());
      } else if (limbs() > 1) {
        if (data()[0] & ~mask_lo(sizeof(T) * 8)) {
          return std::nullopt;
        }
        for (size_t it = 1; it + 1 < limbs(); it++) {
          if (data()[it] != 0) {
            return std::nullopt;
          }
        }
        if (data()[limbs() - 1] & upper_mask()) {
          return std::nullopt;
        }
        return (T) (data()[0]);
      } else {
        return 0;
      }
    }

    template <class T>
    T as_u() const {
      if (std::optional<T> result = as_u_opt<T>()) {
        return *result;
      }
      std::ostringstream stream;
      stream << "BitString ";
      write(stream);
      stream << " is not in range for unsigned integer type of size " << sizeof(T);
      throw std::runtime_error(stream.str());
    }

    bool has_unknown() const {
      return false;
    }

    void write_hex(std::ostream& stream) const {
      stream << width() << "'h";
      uint8_t digit = 0;
      for (size_t it = width(); it-- > 0;) {
        digit = (digit << 1) | (at(it) ? 1 : 0);
        if (it % 4 == 0) {
          stream << "0123456789abcdef"[digit];
          digit = 0;
        }
      }
    }

    always_inline BitString2 operator|(const BitStringBase2& other) const;
    always_inline BitString2 operator&(const BitStringBase2& other) const;
    always_inline BitString2 operator^(const BitStringBase2& other) const;
    always_inline BitString2 operator~() const;
    BitString2 operator-() const;

    BitString2 slice(size_t offset, size_t width) const;
    BitString2 reverse() const;
    BitString2 repeat(size_t count) const;

    BitString2 shl(size_t count) const;
    BitString2 shr_u(size_t count) const;
    BitString2 shr_s(size_t count) const;

    bool lt_u(const BitStringBase2& other) const;
    bool lt_s(const BitStringBase2& other) const;

    BitString2 operator+(const BitStringBase2& other) const;
    BitString2 operator-(const BitStringBase2& other) const;
    BitString2 operator*(const BitStringBase2& other) const;

    std::string as_ascii() const {
      size_t byte_count = (width() + 7) / 8;
      std::string result;
      result.reserve(byte_count);
      for (size_t byte = byte_count; byte-- > 0;) {
        size_t offset = byte * 8;
        size_t byte_width = std::min<size_t>(8, width() - offset);
        result.push_back(char(slice(offset, byte_width).template as_u<uint8_t>()));
      }
      return result;
    }

    void write(std::ostream& stream) const {
      stream << width() << "'b";
      size_t it = width();
      while (it > 0 && !at(it - 1)) {
        it--;
      }
      if (it == 0 && width() > 0) {
        stream << '0';
      } else {
        while (it-- > 0) {
          stream << (at(it) ? '1' : '0');
        }
      }
    }

    std::string to_string() const {
      std::ostringstream stream;
      write(stream);
      return stream.str();
    }
  };

  class BitString2 final: public BitStringBase2<BitString2> {
  private:
    size_t _width = 0;
    union {
      Limb* ptr;
      uint64_t small;
    } _data;
  public:
    BitString2() {}
    BitString2(size_t width): _width(width) {
      if (_width <= 64) {
        _data.small = 0;
      } else {
        _data.ptr = new Limb[limbs()]();
      }
    }

    BitString2(size_t width, uint64_t value): BitString2(width) {
      _Static_assert(sizeof(Limb) == sizeof(uint64_t), "Limb size must be 64 bits");
      data()[0] = value;
    }

    ~BitString2() {
      if (_width > 64) {
        delete[] _data.ptr;
      }
    }

    BitString2(const BitString2& other): _width(other._width) {
      if (_width <= 64) {
        _data.small = other._data.small;
      } else {
        _data.ptr = new Limb[limbs()]();
        std::copy(other._data.ptr, other._data.ptr + limbs(), _data.ptr);
      }
    }

    BitString2(BitString2&& other): _width(other._width) {
      if (_width <= 64) {
        _data.small = other._data.small;
      } else {
        _data.ptr = other._data.ptr;
        other._data.ptr = nullptr;
      }
    }

    BitString2& operator=(const BitString2& other) {
      if (this != &other) {
        if (_width == other._width) {
          copy_from(other);
          return *this;
        }
        this->~BitString2();
        new (this) BitString2(other);
      }
      return *this;
    }

    BitString2& operator=(BitString2&& other) {
      if (this != &other) {
        this->~BitString2();
        new (this) BitString2(std::move(other));
      }
      return *this;
    }

    always_inline const Limb* data() const {
      if (_width <= 64) {
        return &_data.small;
      } else {
        return _data.ptr;
      }
    }

    always_inline Limb* data() {
      if (_width <= 64) {
        return &_data.small;
      } else {
        return _data.ptr;
      }
    }

    always_inline size_t width() const { return _width; }

    BitString2(const std::vector<bool>& bits): BitString2(bits.size()) {
      for (size_t it = 0; it < bits.size(); it++) {
        set(it, bits[it]);
      }
    }

    static BitString2 zeros(size_t width) {
      return BitString2(width);
    }

    static BitString2 ones(size_t width) {
      BitString2 result(width);
      for (size_t it = 0; it < result.limbs(); it++) {
        result.data()[it] = ~(Limb)0;
      }
      return result;
    }

    static BitString2 fully(bool value, size_t width) {
      if (value) {
        return ones(width);
      } else {
        return zeros(width);
      }
    }

    static BitString2 from_bool(bool value) {
      return BitString2(1, value ? 1 : 0);
    }

    static BitString2 random(size_t width) {
      BitString2 result(width);
      for (size_t it = 0; it < width; it++) {
        result.set(it, rand() % 2 == 1);
      }
      return result;
    }

    static BitString2 mask_lower(size_t width, size_t lower_width) {
      BitString2 result(width);
      result.set(0, std::min(width, lower_width), true);
      return result;
    }

    static BitString2 concat(const BitString2& high, const BitString2& low) {
      BitString2 result(high.width() + low.width());
      for (size_t it = 0; it < low.width(); it++) {
        result.set(it, low.at(it));
      }
      for (size_t it = 0; it < high.width(); it++) {
        result.set(low.width() + it, high.at(it));
      }
      return result;
    }
  };

  template <class Self>
  always_inline BitString2 BitStringBase2<Self>::operator|(const BitStringBase2& other) const {
    BitString2 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      result.data()[it] = data()[it] | other.data()[it];
    }
    return result;
  }

  template <class Self>
  always_inline BitString2 BitStringBase2<Self>::operator&(const BitStringBase2& other) const {
    BitString2 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      result.data()[it] = data()[it] & other.data()[it];
    }
    return result;
  }

  template <class Self>
  always_inline BitString2 BitStringBase2<Self>::operator^(const BitStringBase2& other) const {
    assert(width() == other.width());
    BitString2 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      result.data()[it] = data()[it] ^ other.data()[it];
    }
    return result;
  }

  template <class Self>
  always_inline BitString2 BitStringBase2<Self>::operator~() const {
    BitString2 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      result.data()[it] = ~data()[it];
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::shl(size_t count) const {
    BitString2 result(width());
    if (count >= width()) {
      return result;
    }
    size_t inner_count = count % LIMB_WIDTH;
    size_t outer_count = count / LIMB_WIDTH;
    for (size_t it = 0; it < limbs(); it++) {
      Limb lo = it > outer_count ? data()[it - outer_count - 1] : 0;
      Limb self = it >= outer_count ? data()[it - outer_count] : 0;
      result.data()[it] = bitstring::shl(self, lo, inner_count);
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::shr_u(size_t count) const {
    BitString2 result(width());
    if (count >= width()) {
      return result;
    }
    size_t inner_count = count % LIMB_WIDTH;
    size_t outer_count = count / LIMB_WIDTH;
    for (size_t it = 0; it < limbs(); it++) {
      Limb self = masked_limb_with(it + outer_count, false);
      Limb hi = masked_limb_with(it + outer_count + 1, false);
      result.data()[it] = bitstring::shr(hi, self, inner_count);
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::shr_s(size_t count) const {
    BitString2 result(width());
    bool sign = at(width() - 1);
    if (count >= width()) {
      return BitString2::fully(sign, width());
    }
    size_t inner_count = count % LIMB_WIDTH;
    size_t outer_count = count / LIMB_WIDTH;
    for (size_t it = 0; it < limbs(); it++) {
      Limb self = masked_limb_with(it + outer_count, sign);
      Limb hi = masked_limb_with(it + outer_count + 1, sign);
      result.data()[it] = bitstring::shr(hi, self, inner_count);
    }
    return result;
  }

  template <class Self>
  bool BitStringBase2<Self>::lt_u(const BitStringBase2& other) const {
    assert(width() == other.width());
    for (size_t it = limbs(); it-- > 0;) {
      Limb lhs = masked_limb_with(it, false);
      Limb rhs = other.masked_limb_with(it, false);
      if (lhs != rhs) {
        return lhs < rhs;
      }
    }
    return false;
  }

  template <class Self>
  bool BitStringBase2<Self>::lt_s(const BitStringBase2& other) const {
    assert(width() == other.width());
    if (width() == 0) {
      return false;
    }
    bool lhs_sign = at(width() - 1);
    bool rhs_sign = other.at(width() - 1);
    if (lhs_sign != rhs_sign) {
      return lhs_sign;
    }
    return lt_u(other);
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::operator+(const BitStringBase2& other) const {
    assert(width() == other.width());
    BitString2 result(width());
    Limb carry = 0;
    for (size_t it = 0; it < limbs(); it++) {
      bool overflow = false;
      overflow |= __builtin_add_overflow(data()[it], other.data()[it], &result.data()[it]);
      overflow |= __builtin_add_overflow(result.data()[it], carry, &result.data()[it]);
      carry = overflow ? 1 : 0;
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::operator-(const BitStringBase2& other) const {
    assert(width() == other.width());
    BitString2 result(width());
    Limb borrow = 0;
    for (size_t it = 0; it < limbs(); it++) {
      bool overflow = false;
      overflow |= __builtin_sub_overflow(data()[it], other.data()[it], &result.data()[it]);
      overflow |= __builtin_sub_overflow(result.data()[it], borrow, &result.data()[it]);
      borrow = overflow ? 1 : 0;
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::operator*(const BitStringBase2& other) const {
    assert(width() == other.width());
    BitString2 result(width());
    if (limbs() == 1) {
      result.data()[0] = data()[0] * other.data()[0];
    } else {
      for (size_t it = 0; it < width(); it++) {
        if (other.at(it)) {
          result = result + shl(it);
        }
      }
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::operator-() const {
    return BitString2::zeros(width()) - *this;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::slice(size_t offset, size_t width) const {
    assert(offset + width <= this->width());
    BitString2 result(width);
    for (size_t it = 0; it < width; it++) {
      result.set(it, at(offset + it));
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::reverse() const {
    BitString2 result(width());
    for (size_t it = 0; it < width(); it++) {
      result.set(it, at(width() - 1 - it));
    }
    return result;
  }

  template <class Self>
  BitString2 BitStringBase2<Self>::repeat(size_t count) const {
    BitString2 result(width() * count);
    for (size_t rep = 0; rep < count; rep++) {
      for (size_t it = 0; it < width(); it++) {
        result.set(rep * width() + it, at(it));
      }
    }
    return result;
  }

  class BitStringView2 final: public BitStringBase2<BitStringView2> {
  private:
    Limb* _data;
    size_t _width;
  public:
    BitStringView2(Limb* data, size_t width): _data(data), _width(width) {}

    always_inline const Limb* data() const { return _data; }
    always_inline Limb* data() { return _data; }
    always_inline size_t width() const { return _width; }
  };
  
  // a b state
  // 0 0 0
  // 1 0 1
  // 0 1 z
  // 1 1 x
  template <class T>
  struct ABVal {
    T a;
    T b;
  };

  enum class Bit4 {
    Zero = 0,
    One = 1,
    Z = 2,
    X = 3
  };
}

std::ostream& operator<<(std::ostream& stream, const bitstring::Bit4& value) {
  switch (value) {
    case bitstring::Bit4::Zero: stream << '0'; break;
    case bitstring::Bit4::One: stream << '1'; break;
    case bitstring::Bit4::Z: stream << 'z'; break;
    case bitstring::Bit4::X: stream << 'x'; break;
  }
  return stream;
}

namespace bitstring {
  class BitString4;

  template <class Self>
  class BitStringBase4 {
  private:
    template <class> friend class BitStringBase4;

    always_inline ABVal<Limb*> data() { return static_cast<Self*>(this)->data(); }
    always_inline ABVal<const Limb*> data() const { return static_cast<const Self*>(this)->data(); }
  public:
    BitStringBase4() {}

    always_inline size_t width() const { return static_cast<const Self*>(this)->width(); }
    always_inline size_t limbs() const { return limbs_for_width(width()); }

    always_inline BitStringView2 a_val() { return BitStringView2(data().a, width()); }
    always_inline const BitStringView2 a_val() const { return BitStringView2(const_cast<Limb*>(data().a), width()); }
    always_inline BitStringView2 b_val() { return BitStringView2(data().b, width()); }
    always_inline const BitStringView2 b_val() const { return BitStringView2(const_cast<Limb*>(data().b), width()); }

    template <class OtherSelf>
    always_inline void copy_from(const BitStringBase4<OtherSelf>& other) {
      assert(width() == other.width());
      std::copy(other.data().a, other.data().a + limbs(), data().a);
      std::copy(other.data().b, other.data().b + limbs(), data().b);
    }

    template <class OtherSelf>
    bool operator==(const BitStringBase4<OtherSelf>& other) const {
      if (width() != other.width()) {
        return false;
      }
      return a_val() == other.a_val() && b_val() == other.b_val();
    }

    template <class OtherSelf>
    bool operator!=(const BitStringBase4<OtherSelf>& other) const {
      return !(*this == other);
    }

    Bit4 at(size_t index) const {
      assert(index < width());
      if (b_val().at(index)) {
        return a_val().at(index) ? Bit4::X : Bit4::Z;
      } else {
        return a_val().at(index) ? Bit4::One : Bit4::Zero;
      }
    }

    void set(size_t index, Bit4 value) {
      assert(index < width());
      switch (value) {
        case Bit4::Zero: a_val().set(index, false); b_val().set(index, false); break;
        case Bit4::One: a_val().set(index, true); b_val().set(index, false); break;
        case Bit4::Z: a_val().set(index, false); b_val().set(index, true); break;
        case Bit4::X: a_val().set(index, true); b_val().set(index, true); break;
      }
    }

    // other must not be a view that overlaps the overwritten bits
    template <class OtherSelf>
    void set(size_t offset, const BitStringBase4<OtherSelf>& other) {
      assert(offset + other.width() <= width());
      a_val().set(offset, other.a_val());
      b_val().set(offset, other.b_val());
    }

    void fill(Bit4 value) {
      switch (value) {
        case Bit4::Zero: a_val().fill(false); b_val().fill(false); break;
        case Bit4::One: a_val().fill(true); b_val().fill(false); break;
        case Bit4::Z: a_val().fill(false); b_val().fill(true); break;
        case Bit4::X: a_val().fill(true); b_val().fill(true); break;
      }
    }

    bool is_fully(Bit4 value) const {
      switch (value) {
        case Bit4::Zero: return a_val().is_fully(false) && b_val().is_fully(false);
        case Bit4::One: return a_val().is_fully(true) && b_val().is_fully(false);
        case Bit4::Z: return a_val().is_fully(false) && b_val().is_fully(true);
        case Bit4::X: return a_val().is_fully(true) && b_val().is_fully(true);
      }
    }

    template <class T>
    std::optional<T> as_u_opt() const {
      if (!b_val().any()) {
        return a_val().template as_u_opt<T>();
      }
      return std::nullopt;
    }

    template <class T>
    T as_u() const {
      if (std::optional<T> result = as_u_opt<T>()) {
        return *result;
      }
      std::ostringstream stream;
      stream << "BitString ";
      write(stream);
      stream << " is not in range for unsigned integer type of size " << sizeof(T);
      throw std::runtime_error(stream.str());
    }

    bool has_unknown() const {
      return b_val().any();
    }

    void write_hex(std::ostream& stream) const {
      stream << width() << "'h";
      for (size_t it = width(); it-- > 0;) {
        stream << "01zx"[(int) at(it)];
      }
    }

    #define cmp(name, expr) \
      Bit4 name(const BitStringBase4& other) const { \
        if (b_val().any() || other.b_val().any()) { \
          return Bit4::X; \
        } \
        return (expr) ? Bit4::One : Bit4::Zero; \
      }

    Bit4 eq(const BitStringBase4& other) const {
      assert(width() == other.width());
      bool any_unknown = false;
      for (size_t it = 0; it < limbs(); it++) {
        Limb mask = it + 1 == limbs() ? a_val().upper_mask() : ~(Limb)0;
        Limb unknown = (data().b[it] | other.data().b[it]) & mask;
        if (((data().a[it] ^ other.data().a[it]) & ~unknown & mask) != 0) {
          return Bit4::Zero;
        }
        any_unknown |= unknown != 0;
      }
      return any_unknown ? Bit4::X : Bit4::One;
    }

    cmp(lt_u, a_val().lt_u(other.a_val()))
    cmp(lt_s, a_val().lt_s(other.a_val()))

    #undef cmp

    BitString4 resolve(const BitStringBase4& other) const;

    float as_float32() const {
      assert(width() == 32);
      uint32_t value = as_u<uint32_t>();
      return *(float*) &value;
    }

    double as_float64() const {
      assert(width() == 64);
      uint64_t value = as_u<uint64_t>();
      return *(double*) &value;
    }

    #define match(name, wildcard) \
      bool name(const BitStringBase4& other) const { \
        if (width() != other.width()) { \
          return false; \
        } \
        for (size_t it = 0; it < limbs(); it++) { \
          Limb mask = it + 1 == limbs() ? a_val().upper_mask() : ~(Limb)0; \
          Limb diff = (data().a[it] ^ other.data().a[it]) | (data().b[it] ^ other.data().b[it]); \
          if ((diff & ~(wildcard) & mask) != 0) { \
            return false; \
          } \
        } \
        return true; \
      }

    match(match_z, ~other.data().a[it] & other.data().b[it])
    match(match_x_z, other.data().b[it])

    #undef match

    size_t clog2() const {
      size_t result = 0;
      bool found = false;
      for (size_t it = limbs(); it-- > 0;) {
        Limb mask = it + 1 == limbs() ? a_val().upper_mask() : ~(Limb)0;
        Limb ones = data().a[it] & ~data().b[it] & mask;
        if (ones != 0) {
          if (found) {
            return result + 1;
          }
          result = it * LIMB_WIDTH + LIMB_WIDTH - 1 - __builtin_clzll(ones);
          if ((ones & (ones - 1)) != 0) {
            return result + 1;
          }
          found = true;
        }
      }
      return result;
    }

    size_t count_ones() const {
      size_t count = 0;
      for (size_t it = 0; it < limbs(); it++) {
        Limb mask = it + 1 == limbs() ? a_val().upper_mask() : ~(Limb)0;
        count += __builtin_popcountll(data().a[it] & ~data().b[it] & mask);
      }
      return count;
    }

    bool is_one_hot() const {
      return count_ones() == 1;
    }

    bool is_one_hot0() const {
      return count_ones() <= 1;
    }

    BitString4 case_eq(const BitStringBase4& other) const;
    BitString4 div_u(const BitStringBase4& other) const;
    BitString4 div_s(const BitStringBase4& other) const;
    BitString4 mod_u(const BitStringBase4& other) const;
    BitString4 mod_s(const BitStringBase4& other) const;
    BitString4 pow(const BitStringBase4& exponent) const;
    BitString4 mux(const BitStringBase4& a, const BitStringBase4& b) const;

    BitString2 to_bitstring2() const {
      BitString2 result(width());
      for (size_t it = 0; it < limbs(); it++) {
        result.data()[it] = data().a[it] & ~data().b[it];
      }
      return result;
    }

    always_inline BitString4 operator|(const BitStringBase4& other) const;
    always_inline BitString4 operator&(const BitStringBase4& other) const;
    always_inline BitString4 operator^(const BitStringBase4& other) const;
    always_inline BitString4 operator~() const;

    always_inline BitString4 operator+(const BitStringBase4& other) const;
    always_inline BitString4 operator-(const BitStringBase4& other) const;
    always_inline BitString4 operator*(const BitStringBase4& other) const;
    BitString4 operator-() const;

    BitString4 shl(size_t count) const;
    BitString4 shr_u(size_t count) const;
    BitString4 shr_s(size_t count) const;

    BitString4 shl(const BitStringBase4& count) const;
    BitString4 shr_u(const BitStringBase4& count) const;
    BitString4 shr_s(const BitStringBase4& count) const;

    BitString4 slice(size_t offset, size_t width) const;
    BitString4 reverse() const;
    BitString4 repeat(size_t count) const;

    std::string as_ascii() const {
      size_t byte_count = (width() + 7) / 8;
      std::string result;
      result.reserve(byte_count);
      for (size_t byte = byte_count; byte-- > 0;) {
        size_t offset = byte * 8;
        size_t byte_width = std::min<size_t>(8, width() - offset);
        result.push_back(char(slice(offset, byte_width).template as_u<uint8_t>()));
      }
      return result;
    }

    void write(std::ostream& stream) const {
      stream << width() << "'b";
      size_t it = width();
      while (it-- > 0) {
        switch (at(it)) {
          case Bit4::Zero: stream << '0'; break;
          case Bit4::One: stream << '1'; break;
          case Bit4::Z: stream << 'z'; break;
          case Bit4::X: stream << 'x'; break;
        }
      }
    }
  };

  class BitString4 final: public BitStringBase4<BitString4> {
  private:
    size_t _width = 0;
    union {
      ABVal<Limb*> ptr;
      ABVal<Limb> small;
    } _data;
  public:
    BitString4() {}
    BitString4(size_t width): _width(width) {
      if (_width <= 64) {
        _data.small = {0, 0};
      } else {
        _data.ptr = {new Limb[limbs()](), new Limb[limbs()]()};
      }
    }

    BitString4(size_t width, Limb value): BitString4(width) {
      _Static_assert(sizeof(Limb) == sizeof(uint64_t), "Limb size must be 64 bits");
      data().a[0] = value;
      data().b[0] = 0;
    }

    template <class T>
    BitString4(const BitStringBase2<T>& other): BitString4(other.width()) {
      a_val().copy_from(other);
    }

    BitString4(std::string_view string): BitString4(string.size()) {
      for (size_t it = 0; it < string.size(); it++) {
        char chr = string[string.size() - 1 - it];
        switch (chr) {
          case '0': set(it, Bit4::Zero); break;
          case '1': set(it, Bit4::One); break;
          case 'z': 
          case 'Z': set(it, Bit4::Z); break;
          case 'x':
          case 'X': set(it, Bit4::X); break;
          default:
            throw std::invalid_argument("Invalid character in bitstring");
        }
      }
    }

    ~BitString4() {
      if (_width > 64) {
        delete[] _data.ptr.a;
        delete[] _data.ptr.b;
      }
    }

    BitString4(const BitString4& other): _width(other._width) {
      if (_width <= 64) {
        _data.small = other._data.small;
      } else {
        _data.ptr = {new Limb[limbs()](), new Limb[limbs()]()};
        std::copy(other._data.ptr.a, other._data.ptr.a + limbs(), _data.ptr.a);
        std::copy(other._data.ptr.b, other._data.ptr.b + limbs(), _data.ptr.b);
      }
    }

    BitString4(BitString4&& other): _width(other._width) {
      if (_width <= 64) {
        _data.small = other._data.small;
      } else {
        _data.ptr = other._data.ptr;
        other._data.ptr = {nullptr, nullptr};
      }
    }

    BitString4& operator=(const BitString4& other) {
      if (this != &other) {
        if (_width == other._width) {
          copy_from(other);
          return *this;
        }
        this->~BitString4();
        new (this) BitString4(other);
      }
      return *this;
    }

    BitString4& operator=(BitString4&& other) {
      if (this != &other) {
        this->~BitString4();
        new (this) BitString4(std::move(other));
      }
      return *this;
    }

    BitString4(const std::vector<Bit4>& bits): BitString4(bits.size()) {
      for (size_t it = 0; it < bits.size(); it++) {
        set(it, bits[it]);
      }
    }

    static BitString4 zeros(size_t width) {
      return BitString4(width);
    }

    static BitString4 fully(Bit4 value, size_t width) {
      BitString4 result(width);
      Limb a = 0, b = 0;
      switch (value) {
        case Bit4::Zero: a = 0; b = 0; break;
        case Bit4::One: a = ~(Limb)0; b = 0; break;
        case Bit4::Z: a = 0; b = ~(Limb)0; break;
        case Bit4::X: a = ~(Limb)0; b = ~(Limb)0; break;
      }
      for (size_t it = 0; it < result.limbs(); it++) {
        result.data().a[it] = a;
        result.data().b[it] = b;
      }
      return result;
    }

    static BitString4 ones(size_t width) {
      return fully(Bit4::One, width);
    }

    static BitString4 from_bool(bool value) {
      return BitString4(1, value ? 1 : 0);
    }

    static BitString4 random(size_t width) {
      BitString4 result(width);
      for (size_t it = 0; it < width; it++) {
        result.set(it, rand() % 2 == 1 ? Bit4::One : Bit4::Zero);
      }
      return result;
    }

    static BitString4 mask_lower(size_t width, size_t lower_width) {
      BitString4 result(width);
      result.a_val().set(0, std::min(width, lower_width), true);
      return result;
    }

    static BitString4 concat(const BitString4& high, const BitString4& low) {
      BitString4 result(high.width() + low.width());
      for (size_t it = 0; it < low.width(); it++) {
        result.set(it, low.at(it));
      }
      for (size_t it = 0; it < high.width(); it++) {
        result.set(low.width() + it, high.at(it));
      }
      return result;
    }

    always_inline ABVal<const Limb*> data() const {
      if (_width <= 64) {
        return {&_data.small.a, &_data.small.b};
      } else {
        return {_data.ptr.a, _data.ptr.b};
      }
    }

    always_inline ABVal<Limb*> data() {
      if (_width <= 64) {
        return {&_data.small.a, &_data.small.b};
      } else {
        return {_data.ptr.a, _data.ptr.b};
      }
    }

    always_inline size_t width() const { return _width; }
  };

  class BitStringView4 final: public BitStringBase4<BitStringView4> {
  private:
    ABVal<Limb*> _data;
    size_t _width;
  public:
    BitStringView4(ABVal<Limb*> data, size_t width): _data(data), _width(width) {}
    BitStringView4(Limb* a, Limb* b, size_t width): _data({a, b}), _width(width) {}
    
    always_inline ABVal<Limb*> data() { return _data; }
    always_inline ABVal<const Limb*> data() const { return ABVal<const Limb*>{_data.a, _data.b}; }
    always_inline size_t width() const { return _width; }
  };

  template <class Self>
  BitString4 BitStringBase4<Self>::resolve(const BitStringBase4& other) const {
    assert(width() == other.width());
    BitString4 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      Limb unknown_or_both_z = (data().b[it] & (data().a[it] | other.data().b[it])) |
        (other.data().a[it] & other.data().b[it]);
      Limb known_conflict = (data().a[it] ^ other.data().a[it]) & ~(data().b[it] | other.data().b[it]);
      result.data().a[it] = data().a[it] | other.data().a[it];
      result.data().b[it] = unknown_or_both_z | known_conflict;
    }
    return result;
  }

  template <class Self>
  BitString4 BitStringBase4<Self>::case_eq(const BitStringBase4& other) const {
    assert(width() == other.width());
    return BitString4::from_bool(*this == other);
  }

  #define binop(name, invalid, ...) \
    template <class Self> \
    BitString4 BitStringBase4<Self>::name(const BitStringBase4& other) const { \
      assert(width() <= 64); \
      std::optional<uint64_t> a = as_u_opt<uint64_t>(); \
      std::optional<uint64_t> b = other.template as_u_opt<uint64_t>(); \
      if (!a || !b || (invalid)) { \
        return BitString4::fully(Bit4::X, width()); \
      } \
      uint64_t result; \
      __VA_ARGS__ \
      return BitString4(width(), result); \
    }

  binop(div_u, *b == 0, result = *a / *b;)
  binop(mod_u, *b == 0, result = *a % *b;)

  binop(div_s, *b == 0,
    int64_t dividend = sign_extend(*a, width());
    int64_t divisor = sign_extend(*b, other.width());
    result = dividend == INT64_MIN && divisor == -1 ? dividend : dividend / divisor;
  )

  binop(mod_s, *b == 0,
    int64_t dividend = sign_extend(*a, width());
    int64_t divisor = sign_extend(*b, other.width());
    result = dividend == INT64_MIN && divisor == -1 ? 0 : dividend % divisor;
  )

  binop(pow, false,
    result = 1;
    uint64_t factor = *a;
    uint64_t exponent = *b;
    while (exponent != 0) {
      if ((exponent & 1) != 0) {
        result *= factor;
      }
      factor *= factor;
      exponent >>= 1;
    }
  )

  #undef binop

  template <class Self>
  BitString4 BitStringBase4<Self>::mux(const BitStringBase4& a, const BitStringBase4& b) const {
    assert(width() == 1);
    assert(a.width() == b.width());
    BitString4 result(a.width());
    if (at(0) == Bit4::One) {
      result.copy_from(a);
      return result;
    }
    if (at(0) == Bit4::Zero) {
      result.copy_from(b);
      return result;
    }
    for (size_t it = 0; it < a.limbs(); it++) {
      Limb diff = (a.data().a[it] ^ b.data().a[it]) | (a.data().b[it] ^ b.data().b[it]);
      result.data().a[it] = a.data().a[it] | diff;
      result.data().b[it] = a.data().b[it] | diff;
    }
    return result;
  }

  template <class Self>
  always_inline BitString4 BitStringBase4<Self>::operator|(const BitStringBase4& other) const {
    BitString4 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      Limb res_b = (
        (data().b[it] & (~other.data().a[it] | other.data().b[it])) | 
        (other.data().b[it] & (~data().a[it] | data().b[it]))
      );
      result.data().a[it] = data().a[it] | other.data().a[it] | res_b;
      result.data().b[it] = res_b;
    }
    return result;
  }

  template <class Self>
  always_inline BitString4 BitStringBase4<Self>::operator&(const BitStringBase4& other) const {
    BitString4 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      Limb res_b = (
        (data().b[it] | other.data().b[it]) &
        (data().a[it] | data().b[it]) &
        (other.data().a[it] | other.data().b[it])
      );
      result.data().a[it] = (data().a[it] & other.data().a[it]) | res_b;
      result.data().b[it] = res_b;
    }
    return result;
  }

  template <class Self>
  always_inline BitString4 BitStringBase4<Self>::operator^(const BitStringBase4& other) const {
    BitString4 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      Limb res_b = (data().b[it] | other.data().b[it]);
      result.data().a[it] = (data().a[it] ^ other.data().a[it]) | res_b;
      result.data().b[it] = res_b;
    }
    return result;
  }

  template <class Self>
  always_inline BitString4 BitStringBase4<Self>::operator~() const {
    BitString4 result(width());
    for (size_t it = 0; it < limbs(); it++) {
      result.data().a[it] = ~data().a[it] | data().b[it];
      result.data().b[it] = data().b[it];
    }
    return result;
  }

  #define binop(name, expr) \
    template <class Self> \
    always_inline BitString4 BitStringBase4<Self>::name(const BitStringBase4& other) const { \
      assert(width() == other.width()); \
      if (b_val().any() || other.b_val().any()) { \
        return BitString4::fully(Bit4::X, width()); \
      } \
      return BitString4(expr); \
    }
  
  binop(operator+, a_val() + other.a_val())
  binop(operator-, a_val() - other.a_val())
  binop(operator*, a_val() * other.a_val())

  #undef binop

  #define shift(name) \
    template <class Self> \
    BitString4 BitStringBase4<Self>::name(size_t count) const { \
      BitString4 result(width()); \
      result.a_val().copy_from(a_val().name(count)); \
      result.b_val().copy_from(b_val().name(count)); \
      return result; \
    } \
    \
    template <class Self> \
    BitString4 BitStringBase4<Self>::name(const BitStringBase4& count) const { \
      if (count.b_val().any()) { \
        return BitString4::fully(Bit4::X, width()); \
      } \
      return name(count.template as_u_opt<size_t>().value_or(width())); \
    }

  shift(shl)
  shift(shr_u)
  shift(shr_s)

  #undef shift

  template <class Self>
  BitString4 BitStringBase4<Self>::operator-() const {
    return BitString4::zeros(width()) - *this;
  }

  template <class Self>
  BitString4 BitStringBase4<Self>::slice(size_t offset, size_t width) const {
    assert(offset + width <= this->width());
    BitString4 result(width);
    for (size_t it = 0; it < width; it++) {
      result.set(it, at(offset + it));
    }
    return result;
  }

  template <class Self>
  BitString4 BitStringBase4<Self>::reverse() const {
    BitString4 result(width());
    for (size_t it = 0; it < width(); it++) {
      result.set(it, at(width() - 1 - it));
    }
    return result;
  }

  template <class Self>
  BitString4 BitStringBase4<Self>::repeat(size_t count) const {
    BitString4 result(width() * count);
    for (size_t rep = 0; rep < count; rep++) {
      for (size_t it = 0; it < width(); it++) {
        result.set(rep * width() + it, at(it));
      }
    }
    return result;
  }

}

template <class Self>
std::ostream& operator<<(std::ostream& stream, const bitstring::BitStringBase2<Self>& value) {
  value.write(stream);
  return stream;
}

template <class Self>
std::ostream& operator<<(std::ostream& stream, const bitstring::BitStringBase4<Self>& value) {
  value.write(stream);
  return stream;
}

#undef always_inline
