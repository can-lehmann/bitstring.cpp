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

int main() {
  unittest::Suite suite;

  suite.test("constructor").run([]() {
    BitString4 a(100);
    BitString4 b(100);
    unittest_assert(a == b);
  });

  suite.test("set").run([]() {
    Limb ones[] = {~Limb(0), ~Limb(0)};
    Limb a = 0xfa7;
    Limb b = 0xf5c;

    BitString4 small(8);
    small.set(4, BitStringView4({&a, &b}, 4));
    unittest_assert(small.data().a[0] == 0x70);
    unittest_assert(small.data().b[0] == 0xc0);

    BitString4 large(100);
    large.set(0, BitStringView4({ones, ones}, 100));
    large.set(60, BitStringView4({&a, &b}, 8));
    unittest_assert(large.data().a[0] == 0x7fffffffffffffff);
    unittest_assert(large.data().a[1] == 0xffffffffa);
    unittest_assert(large.data().b[0] == 0xcfffffffffffffff);
    unittest_assert(large.data().b[1] == 0xffffffff5);

    large.set(64, small);
    unittest_assert(large.data().a[1] == 0xfffffff70);
    unittest_assert(large.data().b[1] == 0xfffffffc0);
  });

  return suite.finish();
}
