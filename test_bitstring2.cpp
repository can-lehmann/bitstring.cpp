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

#include "bitstring.hpp"

#include "../unittest.cpp/unittest.hpp"

#include <random>
#include <vector>

using namespace bitstring;

template <class Bits>
void check_bits(const Bits& actual, const std::vector<bool>& expected) {
  unittest_assert(actual.width() == expected.size());
  for (size_t index = 0; index < expected.size(); index++) {
    unittest_assert(actual.at(index) == expected[index]);
  }
}

template <class Bits>
void check_random_operations(Bits& a, const Bits& b,
                             std::vector<bool> expected_a,
                             const std::vector<bool>& expected_b,
                             std::mt19937_64& random) {
  size_t width = expected_a.size();
  check_bits(a, expected_a);
  check_bits(b, expected_b);
  std::vector<bool> expected_and(width), expected_or(width), expected_xor(width), expected_not(width);
  bool intersects = false;
  bool all_zero = true;
  bool all_one = true;
  bool changed = false;
  for (size_t index = 0; index < width; index++) {
    expected_and[index] = expected_a[index] && expected_b[index];
    expected_or[index] = expected_a[index] || expected_b[index];
    expected_xor[index] = expected_a[index] != expected_b[index];
    expected_not[index] = !expected_a[index];
    intersects |= expected_and[index];
    all_zero &= !expected_a[index];
    all_one &= expected_a[index];
    changed |= expected_or[index] != expected_a[index];
  }
  check_bits(a & b, expected_and);
  check_bits(a | b, expected_or);
  check_bits(a ^ b, expected_xor);
  check_bits(~a, expected_not);
  unittest_assert((a == b) == (expected_a == expected_b));
  unittest_assert((a != b) == (expected_a != expected_b));
  unittest_assert(a.intersects(b) == intersects);
  unittest_assert(a.is_fully(false) == all_zero);
  unittest_assert(a.is_fully(true) == all_one);
  unittest_assert(a.or_inplace(b) == changed);
  check_bits(a, expected_or);
  unittest_assert(!a.or_inplace(b));
  a |= b;
  check_bits(a, expected_or);
  expected_a = expected_or;
  for (size_t trial = 0; trial < 32; trial++) {
    size_t offset = trial == 0 ? 0 : random() % (width + 1);
    size_t count = trial == 0 ? 0 : random() % (width - offset + 1);
    bool any = false;
    for (size_t index = offset; index < offset + count; index++) {
      any |= expected_a[index];
    }
    unittest_assert(a.any(offset, count) == any);
    bool value = random() % 2;
    a.set(offset, count, value);
    for (size_t index = offset; index < offset + count; index++) {
      expected_a[index] = value;
    }
    check_bits(a, expected_a);
    if (width != 0) {
      size_t index = random() % width;
      a.set(index, !expected_a[index]);
      expected_a[index] = !expected_a[index];
      check_bits(a, expected_a);
    }
  }
}

int main(int argc, char** argv) {
  unittest::Suite suite(argc, argv);

  suite.test("constructor").run([]() {
    unittest_assert(BitString2(10).to_string() == "10'b0");
    unittest_assert(BitString2(0).to_string() == "0'b");
    unittest_assert(BitString2::zeros(128).to_string() == "128'b0");
    unittest_assert(BitString2::ones(10).to_string() == "10'b1111111111");
    unittest_assert(BitString2::fully(true, 3).to_string() == "3'b111");
    unittest_assert(BitString2::fully(false, 2).to_string() == "2'b0");
    unittest_assert(BitString2(32, 10).to_string() == "32'b1010");
    unittest_assert(BitString2(3, ~0).to_string() == "3'b111");
    unittest_assert(BitString2(std::vector<bool>{true, false, true, true}) == BitString2(4, 0b1101));
    unittest_assert(BitString2(std::vector<bool>()).width() == 0);
    unittest_assert(BitString2(std::vector<bool>(129, true)) == BitString2::ones(129));
  });

  suite.test("at").run([]() {
    unittest_assert(BitString2(5, 0b10101).at(0) == true);
    unittest_assert(BitString2(5, 0b10101).at(1) == false);
    unittest_assert(BitString2(5, 0b10101).at(4) == true);
    unittest_assert(BitString2::ones(256).at(255) == true);
  });

  suite.test("set").run([]() {
    BitString2 a(5);
    a.set(0, true);
    unittest_assert(a.to_string() == "5'b1");
    a.set(1, true);
    unittest_assert(a.to_string() == "5'b11");
    a.set(0, false);
    unittest_assert(a.to_string() == "5'b10");
    a.set(2, 3, true);
    unittest_assert(a.to_string() == "5'b11110");
    a.set(0, 2, false);
    std::cout << a.to_string() << std::endl;
    unittest_assert(a.to_string() == "5'b11100");
    a.set(0, 5, false);
    unittest_assert(a.to_string() == "5'b0");
    a.set(1, 3, true);
    unittest_assert(a.to_string() == "5'b1110");
  });

  suite.test("set bitstring").run([]() {
    BitString2 small = BitString2::ones(8);
    small.set(2, BitString2(4, 0b0110));
    unittest_assert(small == BitString2(8, 0b11011011));

    BitString2 large = BitString2::ones(200);
    large.set(60, BitString2::zeros(100));
    unittest_assert(large == BitString2::concat(BitString2::ones(40), BitString2::concat(BitString2::zeros(100), BitString2::ones(60))));

    // Bits above the width of a view are ignored
    Limb limb = 0xff;
    BitString2 target(8);
    target.set(2, BitStringView2(&limb, 3));
    unittest_assert(target == BitString2(8, 0b00011100));
  });

  suite.test("fill").run([]() {
    BitString2 a(5);
    a.fill(true);
    unittest_assert(a.to_string() == "5'b11111");
    a.fill(false);
    unittest_assert(a.to_string() == "5'b0");
  });

  suite.test("any").run([]() {
    unittest_assert(BitString2(5, 0b10101).any(0, 5) == true);
    unittest_assert(BitString2(5, 0b10101).any(1, 3) == true);
    unittest_assert(BitString2(5, 0b10001).any(1, 3) == false);
  });

  suite.test("intersects").run([]() {
    unittest_assert(BitString2(5, 0b10101).intersects(BitString2(5, 0b10000)) == true);
    unittest_assert(BitString2(5, 0b10101).intersects(BitString2(5, 0b01010)) == false);
    unittest_assert(BitString2(5, 0b00000).intersects(BitString2(5, 0b00000)) == false);
    unittest_assert(BitString2(5, 0b11111).intersects(BitString2(5, 0b11111)) == true);
  });

  suite.test("is_fully").run([]() {
    unittest_assert(BitString2(5, 0b11111).is_fully(true) == true);
    unittest_assert(BitString2(5, 0b11110).is_fully(true) == false);
    unittest_assert(BitString2(5, 0b00000).is_fully(false) == true);
    unittest_assert(BitString2(5, 0b00001).is_fully(false) == false);
  });

  suite.test("or_inplace").run([]() {
    BitString2 a(5, 0b10101);
    BitString2 b(5, 0b01010);
    unittest_assert(a.or_inplace(b) == true);
    unittest_assert(a.to_string() == "5'b11111");
    unittest_assert(a.or_inplace(b) == false);
    unittest_assert(a.to_string() == "5'b11111");
  });

  suite.test("operator|").run([]() {
    unittest_assert((BitString2(5, 0b10101) | BitString2(5, 0b01010)).to_string() == "5'b11111");
    unittest_assert((BitString2(5, 0b10101) | BitString2(5, 0b00000)).to_string() == "5'b10101");
    unittest_assert((BitString2(5, 0b00001) | BitString2(5, 0b00010)).to_string() == "5'b11");
  });

  suite.test("operator&").run([]() {
    unittest_assert((BitString2(5, 0b10101) & BitString2(5, 0b01010)).to_string() == "5'b0");
    unittest_assert((BitString2(5, 0b10101) & BitString2(5, 0b11111)).to_string() == "5'b10101");
    unittest_assert((BitString2(5, 0b00111) & BitString2(5, 0b00010)).to_string() == "5'b10");
  });

  suite.test("operator~").run([]() {
    unittest_assert((~BitString2(5, 0b10101)).to_string() == "5'b1010");
    unittest_assert((~BitString2(5, 0b00000)).to_string() == "5'b11111");
    unittest_assert((~BitString2(5, 0b11111)).to_string() == "5'b0");
  });

  suite.test("operator^").run([]() {
    unittest_assert((BitString2(5, 0b10101) ^ BitString2(5, 0b01010)).to_string() == "5'b11111");
    unittest_assert((BitString2(5, 0b10101) ^ BitString2(5, 0b10101)).to_string() == "5'b0");
    unittest_assert((BitString2(5, 0b10101) ^ BitString2(5, 0b00111)).to_string() == "5'b10010");
  });

  suite.test("shl").run([]() {
    unittest_assert(BitString2(5, 0b10101).shl(2).to_string() == "5'b10100");
    unittest_assert(BitString2(5, 0b10101).shl(5).to_string() == "5'b0");
    unittest_assert(BitString2(5, 0b10101).shl(0).to_string() == "5'b10101");
    unittest_assert(BitString2(128, 0b1).shl(127).to_string() == "128'b1" + std::string(127, '0'));
    unittest_assert(BitString2(128, 0b1).shl(0).to_string() == "128'b1");
    unittest_assert(BitString2(128, 0b1).shl(63).to_string() == "128'b1" + std::string(63, '0'));
    unittest_assert(BitString2(128, 0b11).shl(63).to_string() == "128'b11" + std::string(63, '0'));
    unittest_assert(BitString2(128, 0b11).shl(63).shl(1).to_string() == "128'b11" + std::string(64, '0'));
  });

  suite.test("shr_u").run([]() {
    unittest_assert(BitString2(5, 0b10101).shr_u(2).to_string() == "5'b101");
    unittest_assert(BitString2(5, 0b10101).shr_u(5).to_string() == "5'b0");
    unittest_assert(BitString2(128, 0b1).shl(127).shr_u(127).to_string() == "128'b1");
    unittest_assert(BitString2(128, 0b11).shl(63).shr_u(63).to_string() == "128'b11");
    unittest_assert(BitString2(128, 0b11).shl(127).shr_u(127).to_string() == "128'b1");
  });

  suite.test("shr_s").run([]() {
    unittest_assert(BitString2(5, 0b10101).shr_s(2).to_string() == "5'b11101");
    unittest_assert(BitString2(65, 0b1).shl(64).shr_s(64) == BitString2::ones(65));
    unittest_assert(BitString2(65, 0b1).shl(64).shr_s(62) == BitString2::ones(65).shl(2));
  });

  suite.test("lt_u").run([]() {
    unittest_assert(BitString2(5, 0b00001).lt_u(BitString2(5, 0b00010)));
    unittest_assert(!BitString2(5, 0b00010).lt_u(BitString2(5, 0b00001)));
    unittest_assert(!BitString2(5, 0b10101).lt_u(BitString2(5, 0b10101)));
    unittest_assert(BitString2(5, 0b00001).lt_u(BitString2(5, 0b10000)));
    unittest_assert(!BitString2(0).lt_u(BitString2(0)));
    unittest_assert(BitString2(128, 1).lt_u(BitString2(128, 1).shl(100)));
    unittest_assert(!BitString2(128, 1).shl(100).lt_u(BitString2(128, 1)));
    unittest_assert(BitString2(128, 1).shl(100).lt_u(BitString2::ones(128)));
    unittest_assert(!BitString2::ones(128).lt_u(BitString2::ones(128)));
  });

  suite.test("lt_s").run([]() {
    unittest_assert(BitString2(5, 0b10000).lt_s(BitString2(5, 0b00001)));
    unittest_assert(!BitString2(5, 0b00001).lt_s(BitString2(5, 0b10000)));
    unittest_assert(BitString2(5, 0b11111).lt_s(BitString2(5, 0b00000)));
    unittest_assert(BitString2(5, 0b10000).lt_s(BitString2(5, 0b11111)));
    unittest_assert(BitString2(5, 0b00001).lt_s(BitString2(5, 0b00010)));
    unittest_assert(!BitString2(5, 0b00010).lt_s(BitString2(5, 0b00010)));
    unittest_assert(!BitString2(0).lt_s(BitString2(0)));
    unittest_assert(BitString2::ones(128).lt_s(BitString2(128, 0)));
    unittest_assert(!BitString2(128, 0).lt_s(BitString2::ones(128)));
    unittest_assert(BitString2(128, 1).shl(127).lt_s(BitString2(128, 1)));
    unittest_assert(BitString2(128, 1).shl(127).lt_s(BitString2::ones(128)));
  });

  suite.test("operator+").run([]() {
    unittest_assert((BitString2(5, 0b10101) + BitString2(5, 0b01010)).to_string() == "5'b11111");
    unittest_assert((BitString2(5, 0b10101) + BitString2(5, 0b00000)).to_string() == "5'b10101");
    unittest_assert((BitString2(5, 0b00001) + BitString2(5, 0b00010)).to_string() == "5'b11");
    unittest_assert((BitString2::ones(200) + BitString2(200, 1)).to_string() == "200'b0");
  });

  suite.test("operator-").run([]() {
    unittest_assert((BitString2(5, 0b10101) - BitString2(5, 0b01010)).to_string() == "5'b1011");
    unittest_assert((BitString2(5, 0b10101) - BitString2(5, 0b00000)).to_string() == "5'b10101");
    unittest_assert((BitString2(5, 0b00001) - BitString2(5, 0b00010)).to_string() == "5'b11111");
    unittest_assert((BitString2::ones(200) - BitString2(200, 1)).to_string() == "200'b" + std::string(199, '1') + "0");
  });

  suite.test("operator*").run([]() {
    std::cout << (BitString2(128, 2) * BitString2(128, 3)).to_string() << std::endl;
    unittest_assert((BitString2(128, 2) * BitString2(128, 3)).to_string() == "128'b110");
    unittest_assert((BitString2(128, 100) * BitString2(128, 100)) == BitString2(128, 10000));
    unittest_assert((BitString2(5, 2) * BitString2(5, 3)).to_string() == "5'b110");
  });

  suite.test("random operations").run([]() {
    std::mt19937_64 random(0x62737472696e67);
    std::vector<size_t> widths = {0, 1, 2, 7, 8, 31, 32, 63, 64, 65, 127, 128, 129, 255, 256, 257, 1023, 1024, 1025};
    for (size_t trial = 0; trial < 32; trial++) {
      widths.push_back(random() % 2049);
    }
    for (size_t width : widths) {
      for (size_t trial = 0; trial < 32; trial++) {
        BitString2 a(width), b(width);
        for (size_t limb = 0; limb < a.limbs(); limb++) {
          a.data()[limb] = random();
          b.data()[limb] = random();
        }
        std::vector<bool> expected_a(width), expected_b(width);
        for (size_t index = 0; index < width; index++) {
          expected_a[index] = trial == 0 ? false : trial == 1 ? true : bool(random() % 2);
          expected_b[index] = trial < 3 ? expected_a[index] : trial == 3 ? !expected_a[index] : bool(random() % 2);
          a.set(index, expected_a[index]);
          b.set(index, expected_b[index]);
        }
        BitString2 view_a_storage(a), view_b_storage(b);
        BitStringView2 view_a(view_a_storage.data(), width), view_b(view_b_storage.data(), width);
        check_random_operations(a, b, expected_a, expected_b, random);
        check_random_operations(view_a, view_b, expected_a, expected_b, random);
      }
    }
  });

  suite.test("from_bool").run([]() {
    unittest_assert(BitString2::from_bool(true).to_string() == "1'b1");
    unittest_assert(BitString2::from_bool(false).to_string() == "1'b0");
  });

  suite.test("random").run([]() {
    unittest_assert(BitString2::random(0).width() == 0);
    unittest_assert(BitString2::random(100).width() == 100);
  });

  suite.test("mask_lower").run([]() {
    unittest_assert(BitString2::mask_lower(5, 3).to_string() == "5'b111");
    unittest_assert(BitString2::mask_lower(5, 0).to_string() == "5'b0");
    unittest_assert(BitString2::mask_lower(5, 9).to_string() == "5'b11111");
    unittest_assert(BitString2::mask_lower(128, 70) == BitString2::ones(128).shr_u(58));
  });

  suite.test("concat").run([]() {
    unittest_assert(BitString2::concat(BitString2(2, 0b10), BitString2(3, 0b011)).to_string() == "5'b10011");
    unittest_assert(BitString2::concat(BitString2(70, 1), BitString2(60, 0)) == BitString2(130, 1).shl(60));
    unittest_assert(BitString2::concat(BitString2(0), BitString2(0)).width() == 0);
  });

  suite.test("slice").run([]() {
    unittest_assert(BitString2(8, 0b11010110).slice(2, 4).to_string() == "4'b101");
    unittest_assert(BitString2(8, 0b11010110).slice(0, 8) == BitString2(8, 0b11010110));
    unittest_assert(BitString2(8, 0b11010110).slice(3, 0).width() == 0);
    unittest_assert(BitString2(200, 1).shl(150).slice(100, 100) == BitString2(100, 1).shl(50));
  });

  suite.test("reverse").run([]() {
    unittest_assert(BitString2(5, 0b10110).reverse().to_string() == "5'b1101");
    unittest_assert(BitString2(130, 1).reverse() == BitString2(130, 1).shl(129));
  });

  suite.test("repeat").run([]() {
    unittest_assert(BitString2(3, 0b101).repeat(2).to_string() == "6'b101101");
    unittest_assert(BitString2(3, 0b101).repeat(1) == BitString2(3, 0b101));
    unittest_assert(BitString2(3, 0b101).repeat(0).width() == 0);
    unittest_assert(BitString2(1, 1).repeat(100) == BitString2::ones(100));
  });

  suite.test("as_ascii").run([]() {
    unittest_assert(BitString2(16, 0x4142).as_ascii() == "AB");
    unittest_assert(BitString2(24, 0x414243).as_ascii() == "ABC");
    unittest_assert(BitString2(0).as_ascii() == "");
  });

  suite.test("as_u").run([]() {
    unittest_assert(BitString2(8, 200).as_u<uint8_t>() == 200);
    unittest_assert(BitString2(100, 1234).as_u<uint64_t>() == 1234);
    bool thrown = false;
    try {
      BitString2(100, 1).shl(70).as_u<uint64_t>();
    } catch (const std::runtime_error&) {
      thrown = true;
    }
    unittest_assert(thrown);
  });

  suite.test("has_unknown").run([]() {
    unittest_assert(!BitString2(5, 0b10101).has_unknown());
  });

  suite.test("unary operator-").run([]() {
    unittest_assert((-BitString2(5, 1)).to_string() == "5'b11111");
    unittest_assert((-BitString2(5, 0)).to_string() == "5'b0");
    unittest_assert(-BitString2(130, 1) == BitString2::ones(130));
  });

  suite.test("write_hex").run([]() {
    std::ostringstream stream;
    BitString2(12, 0xabc).write_hex(stream);
    unittest_assert(stream.str() == "12'habc");
    std::ostringstream odd_stream;
    BitString2(5, 0x1f).write_hex(odd_stream);
    unittest_assert(odd_stream.str() == "5'h1f");
  });

  // Utilities

  suite.test("utils/mask_lo").run([]() {
    unittest_assert(mask_lo(0) == 0b0);
    unittest_assert(mask_lo(3) == 0b111);
    unittest_assert(mask_lo(LIMB_WIDTH) == ~(Limb)0);
  });
  
  suite.test("utils/mask_between").run([]() {
    unittest_assert(mask_between(0, 0) == 0b0);
    unittest_assert(mask_between(0, 3) == 0b111);
    unittest_assert(mask_between(2, 5) == 0b11100);
    unittest_assert(mask_between(0, LIMB_WIDTH) == ~(Limb)0);
    unittest_assert(mask_between(1, LIMB_WIDTH) == (~Limb(0) ^ 1));
    unittest_assert(mask_between(1, LIMB_WIDTH - 1) == (~Limb(0) ^ 1 ^ (Limb(1) << (LIMB_WIDTH - 1))));
  });

  suite.test("utils/sign_extend").run([]() {
    unittest_assert(sign_extend(0, 0) == 0);
    unittest_assert(sign_extend(0, 1) == 0);
    unittest_assert(sign_extend(1, 1) == -1);
    unittest_assert(sign_extend(0b0111, 4) == 7);
    unittest_assert(sign_extend(0b1000, 4) == -8);
    unittest_assert(sign_extend(0b1111, 4) == -1);
    unittest_assert(sign_extend(uint64_t(1) << 63, 64) == INT64_MIN);
    unittest_assert(sign_extend(UINT64_MAX, 64) == -1);
  });

  return suite.finish();
}
