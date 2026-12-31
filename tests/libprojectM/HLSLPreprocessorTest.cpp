#include <gtest/gtest.h>

#include <HLSLParser.h>
#include <HLSLTree.h>

#include <cstring>
#include <string>

namespace {

std::string Preprocess(const char* source)
{
    M4::Allocator allocator;
    M4::HLSLTree tree(&allocator);
    M4::HLSLParser parser(&allocator, &tree);

    std::string result;
    if (!parser.ApplyPreprocessor("preprocessor.hlsl", source, std::strlen(source), result))
    {
        return "<failed>";
    }
    return result;
}

} // namespace

TEST(HLSLPreprocessor, MacroValueKeepsWhitespaceBetweenTokens)
{
    auto result = Preprocess("#define decl float value\ndecl = 1.0;\n");

    EXPECT_NE(result.find("float value"), std::string::npos) << result;
}

TEST(HLSLPreprocessor, DeclarationMacroIsNotWrappedInParentheses)
{
    // From "Fed + Geiss - Color Pox Remix".
    auto result = Preprocess("#define smp sampler sampler_manyfish;\nsmp\n");

    EXPECT_NE(result.find("sampler sampler_manyfish;"), std::string::npos) << result;
    EXPECT_EQ(result.find("(sampler"), std::string::npos) << result;
}

TEST(HLSLPreprocessor, ExpressionMacroIsStillWrappedInParentheses)
{
    auto result = Preprocess("#define sum 1 + 2\nfloat x = sum * 3;\n");

    EXPECT_NE(result.find("(1 + 2) * 3"), std::string::npos) << result;
}

TEST(HLSLPreprocessor, MacroWithArgumentsKeepsWhitespace)
{
    auto result = Preprocess("#define DECL(name) float name\nDECL(a) = 1.0;\n");

    EXPECT_NE(result.find("float a"), std::string::npos) << result;
}

TEST(HLSLPreprocessor, MacroIsNotReplacedInItsOwnValue)
{
    auto result = Preprocess("#define sin(x) (sin(x) + 1.0)\nfloat a = sin(2.0);\n");

    EXPECT_NE(result.find("(sin(2.0) + 1.0)"), std::string::npos) << result;
}

TEST(HLSLPreprocessor, MacrosUsingEachOtherFail)
{
    EXPECT_EQ(Preprocess("#define A B\n#define B A\nfloat a = A;\n"), "<failed>");
    EXPECT_EQ(Preprocess("#define A B\n#define B C\n#define C B\nfloat a = A;\n"), "<failed>");
}

TEST(HLSLPreprocessor, MacrosMultiplyingInSizeFail)
{
    // Would expand to 2^30 values.
    std::string values;
    std::string nested{"1.0"};
    for (int i = 0; i < 30; i++)
    {
        auto const next = "A" + std::to_string(i + 1);
        values += "#define A" + std::to_string(i) + " " + next + " + " + next + "\n";
        nested = "TWICE(" + nested + ")";
    }

    EXPECT_EQ(Preprocess((values + "#define A30 1.0\nfloat a = A0;\n").c_str()), "<failed>");
    EXPECT_EQ(Preprocess(("#define TWICE(x) x + x\nfloat a = " + nested + ";\n").c_str()), "<failed>");
}

TEST(HLSLPreprocessor, DamagedMacrosFail)
{
    for (auto const* macro : {"#define A(1) 1\n", "#define A(x\n", "#define A(x, 1\n"})
    {
        EXPECT_EQ(Preprocess(macro), "<failed>") << macro;
    }
}

TEST(HLSLPreprocessor, MacroNamedLikeAKeywordIsIgnored)
{
    EXPECT_NE(Preprocess("#define half float\nhalf a = 1.0;\n").find("half a = 1.0;"), std::string::npos);
    EXPECT_NE(Preprocess("#define A 1.0\n#define half float\nhalf a = A;\n").find("(1.0)"), std::string::npos);
    EXPECT_NE(Preprocess("#if 0\n#define half float\n#endif\nhalf a = 1.0;\n").find("half a = 1.0;"), std::string::npos);
}

TEST(HLSLPreprocessor, LastLineWithoutLineBreak)
{
    EXPECT_NE(Preprocess("float a;\n#define A 1").find("float a;"), std::string::npos);
    EXPECT_NE(Preprocess("float a;\n#define A(x) x").find("float a;"), std::string::npos);
    EXPECT_EQ(Preprocess("#if"), "<failed>");
}

TEST(HLSLPreprocessor, NumberSignInMacroValueIsKept)
{
    auto result = Preprocess("#define A(x) x #y# x\nA(1.0)\n");

    EXPECT_NE(result.find("(1.0 #y# 1.0)"), std::string::npos) << result;
}
