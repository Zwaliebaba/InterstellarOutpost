#include "pch.h"

#include "JsonValue.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace NeuronCoreTests
{

TEST_CLASS(JsonValueTests)
{
public:
  TEST_METHOD(ReadsNestedValues)
  {
    Neuron::JsonValue root;
    std::string error;
    Assert::IsTrue(Neuron::JsonValue::Parse("{\"a\": [1, 2.5, true, null], \"b\": \"x\\\"\xC3\xA9\xF0\x9F\x9A\x80\"}", root, error));
    const Neuron::JsonValue* a = root.Find("a");
    Assert::IsNotNull(a);
    Assert::AreEqual(4, static_cast<int>(a->Items().size()));
    Assert::AreEqual(2.5, a->Items()[1].AsNumber());
    Assert::IsTrue(a->Items()[2].AsBool());
    Assert::IsTrue(a->Items()[3].IsNull());
    std::string b;
    Assert::IsTrue(root.ReadString("b", b));
    Assert::AreEqual(std::string("x\"\xC3\xA9\xF0\x9F\x9A\x80"), b);
  }

  TEST_METHOD(ReadIntWantsAWholeNumber)
  {
    Neuron::JsonValue root;
    std::string error;
    Assert::IsTrue(Neuron::JsonValue::Parse(R"({"whole": 12, "fraction": 1.5, "text": "3"})", root, error));
    int value = 0;
    Assert::IsTrue(root.ReadInt("whole", value));
    Assert::AreEqual(12, value);
    Assert::IsFalse(root.ReadInt("fraction", value));
    Assert::IsFalse(root.ReadInt("text", value));
    Assert::IsFalse(root.ReadInt("missing", value));
  }

  TEST_METHOD(RejectsMalformedDocuments)
  {
    Neuron::JsonValue root;
    std::string error;
    Assert::IsFalse(Neuron::JsonValue::Parse(R"({"a": 1,})", root, error));
    Assert::IsFalse(Neuron::JsonValue::Parse(R"({"a": 1} x)", root, error));
    Assert::IsFalse(Neuron::JsonValue::Parse(R"("unterminated)", root, error));
    Assert::IsFalse(Neuron::JsonValue::Parse(std::string(100, '[') + std::string(100, ']'), root, error));
  }
};

} // namespace NeuronCoreTests
