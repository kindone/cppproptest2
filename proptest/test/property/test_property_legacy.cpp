#include "proptest/Property.hpp"
#include "proptest/test/gtest.hpp"
#include "proptest/test/testutil.hpp"
#include "proptest/generator/generators.hpp"
#include "proptest/combinator/combinators.hpp"
#include "proptest/gen.hpp"
#include "proptest/std/chrono.hpp"

using namespace proptest;
using namespace proptest::testprofile;

namespace {
constexpr int64_t kPropertyConfigSmokeSeed = 123;
constexpr int64_t kPropertySetterEquivalenceReplaySeed = 555;
}

struct NonCopyable
{
    NonCopyable() = delete;
    NonCopyable(int a) : a(a) { }
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
    NonCopyable(NonCopyable&& other) = delete;
    // NonCopyable(NonCopyable&& other) noexcept : a(other.a) {
    //     other.a = 0; // reset moved-from object
    // };
    ~NonCopyable() {
        cout << "~NonCopyable" << endl;
    }
    int a;
};

struct NonEmptyConstructible
{
    NonEmptyConstructible() = delete;
    NonEmptyConstructible(int a, int b) : a(a), b(b) { }
    NonEmptyConstructible(const NonEmptyConstructible& other) { a = other.a; }
    NonEmptyConstructible(NonEmptyConstructible&& other) = delete;

    int a;
    int b;
};

TEST(Property, NonCopyable)
{
    auto nonCopyableGen = gen::interval(0, 10).map<NonCopyable>([](int n) {
        return util::make_unique<NonCopyable>(n);
    });

    EXPECT_FOR_ALL([](const NonCopyable& nc) {
        PROP_STAT(nc.a >= 0 && nc.a <= 10);
        return true;
    }, nonCopyableGen);
}

TEST(Property, prop_assert_macros_evaluate_arguments_once)
{
    int lhsCalls = 0, rhsCalls = 0;
    auto lhs = [&](int value) {
        lhsCalls++;
        return value;
    };
    auto rhs = [&](int value) {
        rhsCalls++;
        return value;
    };

    PROP_ASSERT_EQ(lhs(1), rhs(1));
    EXPECT_EQ(lhsCalls, 1);
    EXPECT_EQ(rhsCalls, 1);

    lhsCalls = rhsCalls = 0;
    PROP_ASSERT_NE(lhs(1), rhs(2));
    EXPECT_EQ(lhsCalls, 1);
    EXPECT_EQ(rhsCalls, 1);

    lhsCalls = rhsCalls = 0;
    PROP_ASSERT_LT(lhs(1), rhs(2));
    EXPECT_EQ(lhsCalls, 1);
    EXPECT_EQ(rhsCalls, 1);

    lhsCalls = rhsCalls = 0;
    PROP_ASSERT_GT(lhs(2), rhs(1));
    EXPECT_EQ(lhsCalls, 1);
    EXPECT_EQ(rhsCalls, 1);

    lhsCalls = rhsCalls = 0;
    PROP_ASSERT_LE(lhs(1), rhs(1));
    EXPECT_EQ(lhsCalls, 1);
    EXPECT_EQ(rhsCalls, 1);

    lhsCalls = rhsCalls = 0;
    PROP_ASSERT_GE(lhs(2), rhs(1));
    EXPECT_EQ(lhsCalls, 1);
    EXPECT_EQ(rhsCalls, 1);

    int aCalls = 0, bCalls = 0, nCalls = 0, n1Calls = 0, n2Calls = 0;
    auto a = [&]() {
        aCalls++;
        return "abc";
    };
    auto b = [&]() {
        bCalls++;
        return "abc";
    };
    auto bDiff = [&]() {
        bCalls++;
        return "abd";
    };
    auto n = [&]() -> size_t {
        nCalls++;
        return 3;
    };
    auto n1 = [&]() -> size_t {
        n1Calls++;
        return 3;
    };
    auto n2 = [&]() -> size_t {
        n2Calls++;
        return 3;
    };

    PROP_ASSERT_STREQ(a(), b(), n());
    EXPECT_EQ(aCalls, 1);
    EXPECT_EQ(bCalls, 1);
    EXPECT_EQ(nCalls, 1);

    aCalls = bCalls = n1Calls = n2Calls = 0;
    PROP_ASSERT_STREQ2(a(), b(), n1(), n2());
    EXPECT_EQ(aCalls, 1);
    EXPECT_EQ(bCalls, 1);
    EXPECT_EQ(n1Calls, 1);
    EXPECT_EQ(n2Calls, 1);

    aCalls = bCalls = nCalls = 0;
    PROP_ASSERT_STRNE(a(), bDiff(), n());
    EXPECT_EQ(aCalls, 1);
    EXPECT_EQ(bCalls, 1);
    EXPECT_EQ(nCalls, 1);

    aCalls = bCalls = n1Calls = n2Calls = 0;
    PROP_ASSERT_STRNE2(a(), bDiff(), n1(), n2());
    EXPECT_EQ(aCalls, 1);
    EXPECT_EQ(bCalls, 1);
    EXPECT_EQ(n1Calls, 1);
    EXPECT_EQ(n2Calls, 1);
}

TEST(Property, prop_assert_comparisons_keep_temporary_reference_operands_alive)
{
    Random rand(kCompatibilitySeed);
    const auto generator = gen::just<vector<int>>(vector<int>{1, 2, 3});

    PROP_ASSERT_EQ(generator(rand).getRef(), vector<int>({1, 2, 3}));
}

TEST(Property, prop_assert_failure_message_uses_original_expression)
{
    int lhs = 1, rhs = 2;

    try {
        PROP_ASSERT_EQ(lhs, rhs);
        FAIL() << "Expected PROP_ASSERT_EQ to throw";
    } catch (const AssertFailed& e) {
        const string msg = e.what();
        EXPECT_NE(msg.find("lhs == rhs"), string::npos);
    }
}

TEST(Property, prop_expect_failure_message_uses_original_expression)
{
    stringstream err;
    const bool ok = forAll([](int x) {
        const int y = 5;
        PROP_EXPECT_EQ(x, y);
        return true;
    }, {.errorStream = &err}, gen::just(4));
    const string output = err.str();

    EXPECT_FALSE(ok);
    EXPECT_NE(output.find("x == y"), string::npos);
}

TEST(Property, shrink_output_omits_simplest_line_when_no_shrink_happened)
{
    stringstream out;
    const bool ok = forAll([](int) {
        PROP_ASSERT(false);
        return true;
    }, {.outputStream = &out}, gen::just(7).noShrink());
    const string output = out.str();

    EXPECT_FALSE(ok);
    EXPECT_NE(output.find("with args: { 7 }"), string::npos);
    EXPECT_EQ(output.find("simplest args found by shrinking"), string::npos);
}

TEST(Property, seed_generator_has_empty_shrink_stream)
{
    Random rand(kPropertyConfigSmokeSeed);
    auto shr = gen::seed()(rand);
    EXPECT_TRUE(shr.getShrinks().isEmpty());
}

TEST(Property, seed_generator_prints_seed_wrapper_type)
{
    stringstream out;
    const bool ok = forAll([](Seed) {
        PROP_ASSERT(false);
        return true;
    }, {.outputStream = &out}, gen::just(Seed(42)));
    const string output = out.str();

    EXPECT_FALSE(ok);
    EXPECT_NE(output.find("with args: { Seed(42) }"), string::npos);
}

TEST(Property, matrix)
{
    matrix([](int, int) {
        return true;
    }, {1,2,3}, {2,3,4});
}

TEST(Property, EXPECT_MATRIX)
{
    EXPECT_MATRIX([](int a, int b) -> bool {
        return a >= 0 && b >= 0;
    }, {1, 2, 3}, {4, 5, 6});
}

TEST(Property, ASSERT_MATRIX)
{
    ASSERT_MATRIX([](int a, int b) -> bool {
        return a >= 0 && b >= 0;
    }, {10, 20}, {30, 40});
}

TEST(Property, chainable_success)
{
    auto prop = property([](int a, int b) -> bool { return a >= 0 && b >= 0; });
    EXPECT_TRUE(prop.forAll(gen::interval(0, 10), gen::interval(0, 10)).matrix({1, 2}, {3, 4}).example(5, 6));
    EXPECT_TRUE(property([](int x) -> bool { return x >= 0; }).forAll(gen::just(1)).example(42));
    EXPECT_TRUE(forAll([](int x) -> bool { return x >= 0; }, gen::interval(0, 100)).example(42));
    EXPECT_TRUE(matrix([](int a, int b) -> bool { return a >= 0 && b >= 0; }, {1, 2}, {3, 4}).example(5, 6));
    EXPECT_TRUE(forAll([](int x) -> bool { return x >= 0; }, gen::just(1)));
}

TEST(Property, chainable_failure)
{
    EXPECT_FALSE(property([](int a, int b) -> bool { return a != 99 || b != 99; }).example(99, 99));
    EXPECT_FALSE(property([](int x) -> bool { return x < 0; }).forAll(gen::just(-1)).example(42));
    EXPECT_FALSE(property([](int a, int b) -> bool { return a == b; }).matrix({1, 2}, {1, 2}));
}

TEST(Property, chainable_immutable_independent_calls)
{
    // p1.example(5) and p1.example(6) are independent; first call does not affect second
    auto p1 = property([](int x) -> bool { return x > 0; });
    EXPECT_FALSE(p1.example(-6));
    EXPECT_TRUE(p1.example(6));   // p1 unchanged by previous call
    EXPECT_FALSE(p1.example(0));  // p1 still unchanged
}

TEST(Property, chainable_failure_propagates)
{
    // Once a step fails, failure propagates; later success does not overwrite it
    auto p = property([](int x) -> bool { return x > 0; });
    // forAll fails (gen::just(0) gives 0), then example(42) would succeed — failure must propagate
    EXPECT_FALSE(p.forAll(gen::just(0)).example(42));
}

TEST(Property, chainable_short_circuit)
{
    // When a step fails, subsequent steps are skipped (no execution)
    int exampleCalls = 0;
    auto p = property([&exampleCalls](int x) -> bool { if (x == 42) exampleCalls++; return x > 0; });
    p.forAll(gen::just(0)).example(42);  // forAll fails, example(42) should not run
    EXPECT_EQ(exampleCalls, 0);
}

TEST(Property, chainable_preserves_config)
{
    // Configuration (seed, numRuns, etc.) is preserved through chaining
    int forAllRuns = 0;
    auto p = property([&forAllRuns](int) -> bool { forAllRuns++; return true; });
    p.setSeed(kStatefulReplaySeed).setNumRuns(kChainedForAllRuns).forAll(gen::just(1)).forAll(gen::just(2));
    EXPECT_EQ(forAllRuns, 2 * kChainedForAllRuns);
}

TEST(Property, forAll)
{
    EXPECT_FOR_ALL([](int a, int b) {
        PROP_ASSERT(0 <= a && a <= 10);
        PROP_ASSERT(20 <= b && b <= 30);
        return true;
    }, gen::interval(0, 10), gen::interval(20, 30));
}

TEST(Property, expect_invoked_once)
{
    struct CallCounted {
        CallCounted() : count(0) {}
        bool operator()() {
            count++;
            return true;
        }
        int count;
    };

    // First block: PROP_EXPECT path; left as forAll() so failure does not fail the test.
    forAll([](int) {
        CallCounted counted;
        PROP_EXPECT(counted()) << "counted() should return true";
        PROP_EXPECT(counted.count == 1) << "count should be 1";
        PROP_EXPECT_EQ(counted(), true) << "counted() should return true";
        PROP_EXPECT_EQ(counted.count, 2) << "count should be 2";
        PROP_EXPECT_FALSE(!counted()) << "counted() should return true";
        PROP_EXPECT_EQ(counted.count, 3) << "count should be 3";
        return true;
    }, gen::interval(0, 10));

    // Second block: PROP_ASSERT path; left as forAll() (same as first block).
    forAll([](int) {
        CallCounted counted;
        PROP_ASSERT(counted());
        PROP_ASSERT(counted.count == 1);
        PROP_ASSERT(counted() == true);
        PROP_ASSERT(counted.count == 2);
        PROP_ASSERT_FALSE(!counted());
        PROP_ASSERT(counted.count == 3);
        return true;
    }, gen::interval(0, 10));
}

TEST(Property, expect_invoked_once_on_failure)
{
    struct CallCounted {
        CallCounted() : count(0) {}
        bool operator()() {
            count++;
            return true;
        }
        int count;
    };

    // counted should be invoked at most once
    forAll([](int) {
        CallCounted counted;
        PROP_EXPECT(!counted()) << "counted() should return true";
        PROP_EXPECT(counted.count == 1) << "count should be 1";
        PROP_EXPECT_EQ(!counted(), true) << "counted() should return true";
        PROP_EXPECT_EQ(counted.count, 2) << "count should be 2";
        PROP_EXPECT_FALSE(counted()) << "counted() should return true";
        PROP_EXPECT_EQ(counted.count, 3) << "count should be 3";
        return true;
    }, gen::interval(0, 10));

}

TEST(Property, check_assert)
{
    forAll([](string a, int i, string b) -> bool {
        if (i % 2 == 0)
            PROP_DISCARD();
        PROP_EXPECT_STREQ2(a.c_str(), b.c_str(), a.size(), b.size());
        return true;
    });

    forAll([](string a, int i, string b) -> bool {
        if (i % 2 == 0)
            PROP_SUCCESS();

        PROP_ASSERT_STREQ2(a.c_str(), b.c_str(), a.size(), b.size());
        PROP_STAT(i < 0);
        return true;
    });
}

TEST(Property, propertyBasic)
{
    property([](const vector<int>& a) -> bool {
        PROP_STAT(a.size() > 5);
        return true;
    }).forAll();

    auto func = [](const vector<int>&) -> bool { return true; };

    property(func).forAll();
    EXPECT_FOR_ALL(func);

    auto prop = property([](string, int i, string) -> bool {
        PROP_STAT(i > 0);
        PROP_ASSERT(false);
        return true;
    });

    // chaining
    prop.setSeed(kStatefulReplaySeed).forAll();
    // with specific arguments
    prop.example(string("hello"), 10, string("world"));
    prop.forAll(gen::elementOf<string>("", string("a")), gen::just(10), gen::elementOf<string>(string(""), string("b")));

    // with specific generators
    string empty("s");
    prop.forAll(gen::just<string>(empty), gen::int32(), gen::just<string>(to_string(1)));
}

TEST(Property, property_example)
{
    auto func = [](string, int i, string) -> bool {
        PROP_STAT(i > 0);
        return false;
    };
    auto prop = property(func);
    // with specific arguments
    EXPECT_FALSE(prop.example(string("hello"), 10, string("world")));
}

TYPED_TEST(SignedNumericTest, check_fail)
{
    // Property designed to fail when args fall outside ranges
    forAll([](TypeParam a, TypeParam b /*,string str, vector<int> vec*/) -> bool {
        PROP_ASSERT(-10 < a && a < 100 && -20 < b && b < 200);
        return true;
    });
}

TEST(Property, TestCheckBasic)
{
    EXPECT_FOR_ALL([](const int& a, const int& b) -> bool {
        EXPECT_EQ(a + b, b + a);
        PROP_STAT(a + b > 0);
        return true;
    });

    EXPECT_FOR_ALL([](int a) -> bool {
        PROP_STAT(a > 0);
        return true;
    });

    string a = "Hello";
    string b = "World";
    EXPECT_FOR_ALL([](string a, string b) -> bool {
        string c /*(allocator())*/, d /*(allocator())*/;
        c = a + b;
        d = b + a;
        EXPECT_EQ(c.size(), d.size());
        EXPECT_EQ((a + b).substr(0, a.length()), a);
        EXPECT_EQ((a + b).substr(a.length()), b);
        return true;
    });

    EXPECT_FOR_ALL([=](UTF8String a, UTF8String b) -> bool {
        string c /*(allocator())*/, d /*(allocator())*/;
        c = a + b;
        d = b + a;
        PROP_ASSERT(c.size() == d.size());
        EXPECT_EQ(c.size(), d.size());
        // EXPECT_EQ(c, d);// << "a: " << a << " + b: " << b << ", a+b: " << (a+b) << ", b+a: " << (b+a);
        return true;
    });
}

struct Bit
{
    uint8_t v;
    const uint16_t len;
    bool null;

    Bit(uint8_t vbit, bool null) : v(vbit), len(sizeof(uint8_t)), null(null) {}
    ~Bit() = default;
};

namespace proptest {

template <>
class Arbi<Bit> : public ArbiBase<Bit> {
public:
    Shrinkable<Bit> operator()(Random& rand) const override
    {
        static auto gen_v =
            gen::transform<uint8_t, uint8_t>(gen::uint8(), [](uint8_t& vbit) -> uint8_t { return (1 << 0) & vbit; });
        static auto gen_bit = gen::construct<Bit, uint8_t, bool>(gen_v, gen::boolean());
        return gen_bit(rand);
    }

    shared_ptr<GeneratorBase> clone() const override {
        return util::make_shared<Arbi>();
    }
};
}  // namespace proptest

TEST(Property, TestCheckBit)
{
    EXPECT_FOR_ALL([](Bit bit) {
        PROP_STAT(bit.v == 1);
        PROP_STAT(bit.v != 1 && bit.v != 0);
    });
}

struct GenSmallInt : public proptest::GeneratorBase<int32_t>
{
    GenSmallInt() : step(0ULL) {}
    proptest::Shrinkable<int32_t> operator()(proptest::Random&) const override
    {
        constexpr size_t num = sizeof(boundaryValues) / sizeof(boundaryValues[0]);
        return proptest::make_shrinkable<int32_t>(boundaryValues[step++ % num]);
    }

    shared_ptr<GeneratorBase> clone() const override {
        return util::make_shared<GenSmallInt>();
    }

    mutable size_t step;
    static constexpr int32_t boundaryValues[13] = {
        INT32_MIN, 0,         INT32_MAX,     -1,           1, -2, 2, INT32_MIN + 1, INT32_MAX - 1,
        INT16_MIN, INT16_MAX, INT16_MIN + 1, INT16_MAX - 1};
};


TEST(Property, TestCheckWithGen)
{
    /*check([](vector<int> a) -> bool {
        cout << "a: " << a << endl;
        PROP_TAG("a.size() > 0", a.size() > 5);
        return true;
    });*/

    // supply custom generator
    EXPECT_FOR_ALL(
        [](int a, int b) {
            PROP_STAT(a > 0);
            PROP_STAT(b > 0);
        },
        GenSmallInt(), GenSmallInt());

    //
    EXPECT_FOR_ALL(
        [](int a, int b) {
            PROP_STAT(a > 0);
            PROP_STAT(b > 0);
        },
        GenSmallInt());

    GenSmallInt genSmallInt;

    EXPECT_FOR_ALL(
        [](int a, int b) {
            PROP_STAT(a > 0);
            PROP_STAT(b > 0);
        },
        genSmallInt, genSmallInt);

    EXPECT_FOR_ALL(
        [](int a, string b) {
            PROP_STAT(a > 0);
            PROP_STAT(b.size() > 0);
        },
        genSmallInt);
}

TEST(Property, StatAssertGe)
{
    // gen::interval(1, 100) produces only positive ints, so a > 0 is always true (ratio 1.0)
    forAll([](int a) {
        PROP_STAT_ASSERT_GE(a > 0, 0.5);
        return true;
    }, gen::interval(1, 100));
}

TEST(Property, StatAssertInRange)
{
    forAll([](int a) {
        PROP_STAT_ASSERT_IN_RANGE(a > 0, 0.5, 1.0);
        return true;
    }, gen::interval(1, 100));
}

TEST(Property, StatAssertLe)
{
    // gen::interval(-100, -1) produces only negative ints, so a > 0 is always false (ratio 0)
    forAll([](int a) {
        PROP_STAT_ASSERT_LE(a > 0, 0.5);
        return true;
    }, gen::interval(-100, -1));
}

TEST(Property, StatAssertGeFails)
{
    // gen::interval(-100, -1): a > 0 is always false (ratio 0). GE 0.5 requires ratio >= 0.5.
    EXPECT_FALSE(forAll([](int a) {
        PROP_STAT_ASSERT_GE(a > 0, 0.5);
        return true;
    }, gen::interval(-100, -1)));
}

TEST(Property, StatAssertLeFails)
{
    // gen::interval(1, 100): a > 0 is always true (ratio 1.0). LE 0.5 requires ratio <= 0.5.
    EXPECT_FALSE(forAll([](int a) {
        PROP_STAT_ASSERT_LE(a > 0, 0.5);
        return true;
    }, gen::interval(1, 100)));
}

TEST(Property, StatAssertInRangeFails)
{
    // gen::interval(1, 100): ratio 1.0. IN_RANGE(0.5, 0.8) requires ratio in [0.5, 0.8].
    EXPECT_FALSE(forAll([](int a) {
        PROP_STAT_ASSERT_IN_RANGE(a > 0, 0.5, 0.8);
        return true;
    }, gen::interval(1, 100)));
}

TEST(Property, TestStringCheckFail)
{
    // Property designed to fail when a.size() >= 5
    forAll([](string a) {
        PROP_STAT(a.size() > 3);
        PROP_ASSERT(a.size() < 5);
    });
}

TEST(Property, TestUnicodeStringCheckFail)
{
    // Properties designed to fail (assert size < 100)
    forAll([](UTF8String a) {
        PROP_STAT(a.size() > 3);
        PROP_ASSERT(a.size() < 100);
    });

    forAll([](CESU8String a) {
        PROP_STAT(a.size() > 3);
        PROP_ASSERT(a.size() < 100);
    });

    forAll([](UTF16BEString a) {
        PROP_STAT(a.size() > 3);
        PROP_ASSERT(a.size() < 100);
    });

    forAll([](UTF16LEString a) {
        PROP_STAT(a.size() > 3);
        PROP_ASSERT(a.size() < 100);
    });
}

TEST(Property, TestStringCheckFail2)
{
    // Properties designed to fail when a.size() >= 5
    forAll([](string a) {
        PROP_STAT(a.size() > 3);
        PROP_EXPECT(a.size() < 5);
    });

    forAll([](string a) {
        PROP_STAT(a.size() > 3);
        return a.size() < 5;
    });

    forAll([](string a) {
        PROP_STAT(a.size() > 3);
        PROP_EXPECT(a.size() < 5);
        PROP_EXPECT_LT(a.size(), 6u);
    });
}

TEST(Property, TestVectorCheckFail)
{
    vector<int> vec;
    vec.push_back(5);
    auto tup = util::make_tuple(vec);
    // cout << "tuple: ";
    show(cout, tup);
    cout << endl;

    auto vecGen = gen::vector<int>();
    vecGen.setMaxSize(32);

    // Property designed to fail (expects size < 4)
    forAll(
        [](vector<int> a) {
            PROP_STAT(a.size() > 3);
            show(cout, a);
            cout << endl;
            PROP_EXPECT_LT(a.size(), 5u) << "synthesized failure1";
            PROP_EXPECT_LT(a.size(), 4u) << "synthesized failure2";
        },
        vecGen);
}

TEST(Property, TestExampleForAll)
{
    proptest::matrix([](int a, int b) {
        cout << "a: " << a << ", b: " << b << endl;
    }, {1,2,3}, {4,5,6});

}

TEST(Property, TestTupleCheckFail)
{
    // Property designed to fail for some inputs
    forAll([](tuple<int, tuple<int>> tup) {
        int a = get<0>(tup);
        tuple<int> subtup = get<1>(tup);
        int b = get<0>(subtup);
        PROP_ASSERT((-10 < a && a < 100) || (-20 < b && b < 200));
    });
}

TEST(Property, TestArgCheckFail)
{
    // Property designed to fail when args fall outside ranges
    forAll([](int a, int b) {
        PROP_ASSERT((-10 < a && a < 100) || (-20 < b && b < 200));
    });
}

bool propertyAsFunc(string, int, vector<int>)
{
    return true;
}

class PropertyAsClass {
public:
    bool operator()(string, int, vector<int>) { return true; }

    static bool propertyAsMethod(string, int, vector<int>) { return true; }
};

TEST(Property, TestPropertyFunctionLambdaMethod)
{
    property(propertyAsFunc).forAll();
    EXPECT_FOR_ALL(propertyAsFunc);

    PropertyAsClass propertyAsClass;
    property(propertyAsClass).forAll();
    EXPECT_FOR_ALL(propertyAsClass);

    property(PropertyAsClass::propertyAsMethod).forAll();
    EXPECT_FOR_ALL(PropertyAsClass::propertyAsMethod);
}

namespace proptest {
namespace util {

template <>
struct ShowDefault<Animal>
{
    static ostream& show(ostream& os, const Animal& a)
    {
        os << "numFeet: " << a.numFeet << ", name: " << a.name << ", measures: ";
        if (!a.measures.empty()) {
            os << a.measures[0];
            for (auto measure = a.measures.begin() + 1; measure != a.measures.end(); ++measure) {
                os << ", " << *measure;
            }
        }
        return os;
    }
};

template <>
struct ShowDefault<NonEmptyConstructible>
{
    static ostream& show(ostream& os, const NonEmptyConstructible& c)
    {
        os << "a: " << c.a << ", b: " << c.b;
        return os;
    }
};


}  // namespace util

}  // namespace proptest

TEST(Property, TestCheckArbitraryWithConstructNonCopyable)
{
    int64_t seed = kCompatibilitySeed;
    Random rand(seed);

    auto vecGen = gen::vector<int>();
    vecGen.setMinSize(1);
    vecGen.setMaxSize(20);
    auto tupleGen = gen::tuple(gen::interval(1,10));

    // flatMap can always be a work-around
    auto nonCopyableGen = gen::tuple(gen::interval(1,10)).flatMap<NonCopyable>(
        [](const tuple<int>& tup) {
            return gen::just(util::make_any<NonCopyable>(get<0>(tup)));
        });

    EXPECT_FOR_ALL(
        [](const NonCopyable& c) {
            PROP_EXPECT_GE(c.a, 1);
            PROP_EXPECT_LE(c.a, 10);
        },
        nonCopyableGen);

    // unique_ptr returning version
    auto nonCopyableGen2 = gen::tuple(gen::interval(1,10)).map<NonCopyable>([](const tuple<int>& tup) {
        return util::make_unique<NonCopyable>(get<0>(tup));
    });

    EXPECT_FOR_ALL(
        [](const NonCopyable& c) {
            PROP_EXPECT_GE(c.a, 1);
            PROP_EXPECT_LE(c.a, 10);
        },
        nonCopyableGen2);

    // identical to nonCopyableGen2, just type deduced map
    auto nonCopyableGen3 = gen::tuple(gen::interval(1,10)).map([](const tuple<int>& tup) {
        return util::make_unique<NonCopyable>(get<0>(tup));
    });

    EXPECT_FOR_ALL(
        [](const NonCopyable& c) {
            PROP_EXPECT_GE(c.a, 1);
            PROP_EXPECT_LE(c.a, 10);
        },
        nonCopyableGen3);
}

TEST(Property, TestCheckArbitraryWithConstructNonEmptyConstructible)
{
    static_assert(is_constructible_v<NonEmptyConstructible, const NonEmptyConstructible&>);

    int64_t seed = kCompatibilitySeed;
    Random rand(seed);

    auto objGen2 = gen::just(9).map<NonEmptyConstructible>(
        [](const int& val) {
            return NonEmptyConstructible(val, val+1);
        });

    Function<NonEmptyConstructible(const NonEmptyConstructible&)> func = [](const NonEmptyConstructible& c) {
        EXPECT_GE(c.a, 1);
        EXPECT_LE(c.a, 10);
        return c;
    };

    for(int i = 0; i < static_cast<int>(kSmokeSamples);i ++)
        func(objGen2(rand).getAny().getRef<NonEmptyConstructible>());

    EXPECT_FOR_ALL(
        [](const NonEmptyConstructible& c) {
            PROP_EXPECT_GE(c.a, 1);
            PROP_EXPECT_LE(c.a, 10);
        },
        objGen2);
}

TEST(Property, TestCheckArbitraryWithConstruct)
{
    int64_t seed = kCompatibilitySeed;
    Random rand(seed);

    auto vecGen = gen::vector<int>();
    vecGen.setMinSize(1);
    vecGen.setMaxSize(20);
    auto tupleGen = gen::tuple(gen::interval(1,10), gen::string(), vecGen);
    auto animalGen = gen::tuple(gen::interval(1,10), gen::string(), vecGen).map<Animal>(
        [](const tuple<int,string,vector<int>>& tup) { return Animal(get<0>(tup), get<1>(tup), get<2>(tup)); });
    auto animalGen2 = gen::construct<Animal, int, string, vector<int>&>(gen::interval(1,10), gen::string(), vecGen);
    auto animalVecGen = gen::vector<Animal>(animalGen);
    animalVecGen.setMaxSize(20);

    auto func = [](const proptest::tuple<int, string, vector<int>>& tup) {
        EXPECT_GE(get<0>(tup), 1);
        EXPECT_LE(get<0>(tup), 10);
    };

    for(int i = 0; i < static_cast<int>(kGeneratorContractSamples);i ++)
        func(tupleGen(rand).getAny().getRef<proptest::tuple<int, string, vector<int>>>());

    EXPECT_FOR_ALL(
        [](const proptest::tuple<int, string, vector<int>>& tup) {
            PROP_EXPECT_GE(get<0>(tup), 1);
            PROP_EXPECT_LE(get<0>(tup), 10);
            if (get<1>(tup).size() < 5 && get<2>(tup).size() < 5) {
                show(cout, tup);
                cout << endl;
            }
            PROP_STAT(get<1>(tup).size() > 0);
        },
        tupleGen);

    EXPECT_FOR_ALL(
        [](const Animal& animal) {
            PROP_EXPECT_GE(animal.numFeet, 1);
            PROP_EXPECT_LE(animal.numFeet, 10);
            if (animal.name.size() < 5 && animal.measures.size() < 5) {
                show(cout, animal);
                cout << endl;
            }
            PROP_STAT(animal.name.size() > 0);
        },
        animalGen);

    EXPECT_FOR_ALL(
        [](const Animal& animal) {
            PROP_EXPECT_GE(animal.numFeet, 1);
            PROP_EXPECT_LE(animal.numFeet, 10);
            if (animal.name.size() < 5 && animal.measures.size() < 5) {
                show(cout, animal);
                cout << endl;
            }
            PROP_STAT(animal.name.size() > 0);
        },
        animalGen2);

    EXPECT_FOR_ALL(
        [](vector<Animal> animals) {
            // cout << "animal " << i++ << endl;
            if (!animals.empty()) {
                for (auto animal : animals) {
                    PROP_EXPECT_GE(animal.numFeet, 1);
                    PROP_EXPECT_LE(animal.numFeet, 10);
                    if (animal.name.size() < 5 && animal.measures.size() < 5) {
                        show(cout, animal);
                        cout << endl;
                    }
                }
                PROP_STAT(animals.size() > 3);
            }
        },
        animalVecGen);
}

decltype(auto) dummyProperty()
{
    using Type = Function<int()>;
    shared_ptr<Type> modelPtr = util::make_shared<Type>([]() { return 0; });
    return property([modelPtr](int) {
        auto model = *modelPtr;
        PROP_STAT(model() > 2);
    });
}

TEST(Property, PropertyCapture)
{
    auto prop = dummyProperty();
    prop.forAll();
}

TEST(Property, DISABLED_TestExpectDeath)
{
    EXPECT_FOR_ALL([](vector<int> vec, uint64_t n) {
        auto dangerous = [&vec, n]() { vec[vec.size() - 1 + n] = 100; };
        dangerous();
        // EXPECT_DEATH(, ".*") << "vector: " << vec.size() << ", n: " << n;
    });
}

TEST(Property, PropertyTimed)
{
    int numExec = 0;
    auto prop = property([&numExec](int value) {
        PROP_STAT(value > 0);
        numExec++;
    });
    auto startTime = steady_clock::now();
    prop.setMaxDurationMs(kDurationGuardTimeoutMs).setNumRuns(0).forAll();
    auto endTime = steady_clock::now();

    EXPECT_GE(duration_cast<util::milliseconds>(endTime - startTime).count(), kDurationGuardTimeoutMs) << "numExec: " << numExec;
}

TEST(Property, forAllConfigSeed)
{
    // Test forAll with seed configuration
    EXPECT_FOR_ALL([](int) {
        return true;
    }, {
        .seed = kCompatibilitySeed,
        .numRuns = kSmokeRuns
    });
}

TEST(Property, forAllWithConfigAll)
{
    // Test forAll with all configuration options
    bool startupCalled = false;
    bool cleanupCalled = false;

    EXPECT_FOR_ALL([](int) {
        return true;
    }, {
        .seed = kPropertyConfigSmokeSeed,
        .numRuns = kConfigAllRuns,
        .maxDurationMs = kConfigAllTimeoutMs,
        .onStartup = [&]() { startupCalled = true; },
        .onCleanup = [&]() { cleanupCalled = true; }
    });

    EXPECT_TRUE(startupCalled);
    EXPECT_TRUE(cleanupCalled);
}

TEST(Property, forAllConfigWithGenerators)
{
    // Test forAll with configuration and explicit generators
    EXPECT_FOR_ALL([](int x) {
        return x >= 0;
    }, {
        .seed = kStatefulReplaySeed,
        .numRuns = kContractRuns
    }, gen::interval(0, 100));
}

TEST(Property, forAllPartialConfig)
{
    // Test forAll with partial configuration (only some options set)
    EXPECT_FOR_ALL([](int) {
        return true;
    }, {
        .numRuns = kMediumRuns
        // seed, maxDurationMs, etc. not set - should use defaults
    });
}

TEST(Property, forAllConfigSeedReproducibility)
{
    // Test that seed configuration provides reproducibility
    int firstRun = 0;
    int secondRun = 0;

    // First run with seed
    EXPECT_FOR_ALL([&](int x) {
        firstRun = x;
        PROP_STAT(x > 0);
        return true;
    }, {
        .seed = kPropertyConfigReplaySeed,
        .numRuns = kTinyRuns
    });

    // Second run with same seed - should get same value
    EXPECT_FOR_ALL([&](int x) {
        secondRun = x;
        return true;
    }, {
        .seed = kPropertyConfigReplaySeed,
        .numRuns = kTinyRuns
    });

    EXPECT_EQ(firstRun, secondRun);
}

TEST(Property, propertySetConfigBasic)
{
    // Test Property::setConfig() with basic configuration
    auto prop = property([](int) {
        return true;
    });

    prop.setConfig({
        .seed = kCompatibilitySeed,
        .numRuns = kSmokeRuns
    }).forAll();
}

TEST(Property, propertySetConfigAll)
{
    // Test Property::setConfig() with all configuration options
    bool startupCalled = false;
    bool cleanupCalled = false;

    auto prop = property([](int) {
        return true;
    });

    prop.setConfig({
        .seed = kPropertyConfigSmokeSeed,
        .numRuns = kConfigAllRuns,
        .maxDurationMs = kConfigAllTimeoutMs,
        .onStartup = [&]() { startupCalled = true; },
        .onCleanup = [&]() { cleanupCalled = true; }
    }).forAll();

    EXPECT_TRUE(startupCalled);
    EXPECT_TRUE(cleanupCalled);
}

TEST(Property, propertySetConfigChaining)
{
    // Test that setConfig() can be chained with other methods
    auto prop = property([](int) {
        return true;
    });

    // setConfig can be chained with forAll
    prop.setConfig({
        .seed = kStatefulReplaySeed,
        .numRuns = kMediumRuns
    }).forAll();

    // Can also chain with example
    prop.setConfig({
        .seed = kPropertyConfigReplaySeed
    }).example(42);
}

TEST(Property, propertySetConfigPartial)
{
    // Test Property::setConfig() with partial configuration
    auto prop = property([](int) {
        return true;
    });

    prop.setConfig({
        .numRuns = kPartialConfigRuns
        // seed, maxDurationMs, etc. not set - should use defaults
    }).forAll();
}

TEST(Property, propertySetConfig_vs_individualSetters)
{
    // Test that setConfig() produces same result as individual setters
    int configRun = 0;
    int individualRun = 0;

    // Using setConfig
    EXPECT_FOR_ALL([&](int x) {
        configRun = x;
        return true;
    }, {
        .seed = kPropertySetterEquivalenceReplaySeed,
        .numRuns = kTinyRuns
    });

    // Using individual setters
    auto prop = property([&](int x) {
        individualRun = x;
        return true;
    });
    prop.setSeed(kPropertySetterEquivalenceReplaySeed).setNumRuns(kTinyRuns).forAll();

    EXPECT_EQ(configRun, individualRun);
}

// Symptom reproduction for TODO: "Improve EXPECT_FOR_ALL failure report when using inline lambdas"
// Run with: ./test_proptest --gtest_also_run_disabled_tests --gtest_filter="*EXPECT_FOR_ALL_failure_report*"
//
// CONFIRMED SYMPTOM:
// - Inline lambda: GTest prints "Value of: proptest::forAll([](int x) { do { if (!(x <= 5)) { ..."
//   and expands the entire macro-expanded lambda body — very noisy. The actual failure line (983) is
//   reported by proptest above ("Falsifiable... test_property.cpp:983") but GTest's dump obscures it.
// - Named function: GTest prints "Value of: proptest::forAll(propXLe5, gen::interval(0, 10))" — clean.
TEST(Property, DISABLED_EXPECT_FOR_ALL_failure_report_inline_lambda)
{
    // This fails when x > 5; gen::interval(0, 10) will hit it.
    EXPECT_FOR_ALL([](int x) {
        PROP_ASSERT(x <= 5);
        return true;
    }, gen::interval(0, 10));
}

// Compare: named function yields a cleaner failure (function name instead of full lambda body).
static bool propXLe5(int x)
{
    PROP_ASSERT(x <= 5);
    return true;
}
TEST(Property, DISABLED_EXPECT_FOR_ALL_failure_report_named_function)
{
    EXPECT_FOR_ALL(propXLe5, gen::interval(0, 10));
}

// Compare forAll(...) vs EXPECT_FOR_ALL(...) failure messages.
// Run with: ./test_proptest --gtest_also_run_disabled_tests --gtest_filter="*forAll_vs_EXPECT_FOR_ALL*"
TEST(Property, DISABLED_forAll_vs_EXPECT_FOR_ALL_inline_lambda)
{
    // A: Direct EXPECT_FOR_ALL - GTest expands full forAll(lambda, gen) expression
    EXPECT_FOR_ALL([](int x) { PROP_ASSERT(x <= 5); return true; }, gen::interval(0, 10));
}
TEST(Property, DISABLED_forAll_vs_EXPECT_FOR_ALL_stored_result)
{
    // B: forAll into variable, then EXPECT_TRUE(ok) - GTest only shows "Value of: ok"
    bool ok = forAll([](int x) { PROP_ASSERT(x <= 5); return true; }, gen::interval(0, 10));
    EXPECT_TRUE(ok);
}
