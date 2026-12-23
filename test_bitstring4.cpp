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

using namespace bitstring;

static bool get_bit(const Limb* data, size_t index) {
  return (data[index / 64] >> (index % 64)) & 1;
}

int main() {
  unittest::Suite suite;

  suite.test("constructor").run([]() {
    BitString4 a(100);
    BitString4 b(100);
    unittest_assert(a == b);
  });

  suite.test("set").run([]() {
    // The source has garbage above every tested width, which must be ignored.
    const Limb src_a[] = {0x0123456789abcdef, 0xfedcba9876543210, 0xa5a5a5a55a5a5a5a};
    const Limb src_b[] = {0xdeadbeefcafebabe, 0x0011223344556677, 0x8899aabbccddeeff};
    const Limb fill_a[] = {0xf0f0a5a5c3c39696, 0x123456789abcdef0, 0x0f1e2d3c4b5a6978};
    const Limb fill_b[] = {0x5555aaaa3333cccc, 0x0ff00ff0f00ff00f, 0x13579bdf02468ace};

    for (size_t dst_width : {0, 1, 63, 64, 65, 128, 130, 192}) {
      for (size_t width = 0; width <= dst_width; width++) {
        for (size_t offset = 0; offset + width <= dst_width; offset++) {
          BitString4 dst(dst_width);
          dst.set(0, BitStringView4({fill_a, fill_b}, dst_width));
          dst.set(offset, BitStringView4({src_a, src_b}, width));

          for (size_t i = 0; i < dst.limbs() * 64; i++) {
            bool expected_a = i < dst_width && get_bit(fill_a, i);
            bool expected_b = i < dst_width && get_bit(fill_b, i);
            if (i >= offset && i < offset + width) {
              expected_a = get_bit(src_a, i - offset);
              expected_b = get_bit(src_b, i - offset);
            }
            unittest_assert(get_bit(dst.data().a, i) == expected_a);
            unittest_assert(get_bit(dst.data().b, i) == expected_b);
          }
        }
      }
    }
  });

  suite.test("set BitString4").run([]() {
    const Limb a = 0xff;
    const Limb b = 0x0f;
    BitString4 src(8);
    src.set(0, BitStringView4({&a, &b}, 8));
    BitString4 dst(100);
    dst.set(60, src);
    unittest_assert(dst.data().a[0] == a << 60);
    unittest_assert(dst.data().a[1] == a >> 4);
    unittest_assert(dst.data().b[0] == b << 60);
    unittest_assert(dst.data().b[1] == b >> 4);
  });

  return suite.finish();
}
