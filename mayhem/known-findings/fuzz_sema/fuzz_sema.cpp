// Parse C text, then run the whole semantic pipeline (declaration binding, type canonicalization,
// typedef-name resolution, type checking) through Compilation's public API.
// First 3 bytes: dialect, disambiguation mode, inference on/off. The rest is a full C translation unit.
#include "C/parser/ParseOptions.h"
#include "C/parser/LanguageDialect.h"
#include "C/parser/TextCompleteness.h"
#include "C/parser/TextPreprocessingState.h"
#include "C/sema/Compilation.h"
#include "C/sema/InferenceOptions.h"
#include "C/sema/PlatformOptions.h"
#include "C/sema/SemanticModel.h"
#include "C/syntax/SyntaxTree.h"

#include <cstdint>
#include <cstddef>
#include <memory>
#include <sstream>
#include <string>

using namespace psy;
using namespace psy::C;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 3)
        return -1;

    static const LanguageDialect::Std stds[] = {
        LanguageDialect::Std::C89_90, LanguageDialect::Std::C99,
        LanguageDialect::Std::C11, LanguageDialect::Std::C17_18 };
    static const ParseOptions::DisambiguationMode modes[] = {
        ParseOptions::DisambiguationMode::None,
        ParseOptions::DisambiguationMode::Algorithmic,
        ParseOptions::DisambiguationMode::Heuristic,
        ParseOptions::DisambiguationMode::AlgorithmicAndHeuristic };

    ParseOptions opts{ LanguageDialect(stds[data[0] & 3]) };
    opts.setDisambiguationMode(modes[data[1] & 3]);

    InferenceOptions inferOpts;
    inferOpts.enable_DeclarationAndTypeInference(data[2] & 1);
    PlatformOptions platOpts;
    if (data[2] & 2)
        platOpts.setMaxValueOf(PlatformOptions::ArithmeticIntegerType::Int_S, 32767);

    std::string text(reinterpret_cast<const char*>(data) + 3, size - 3);
    auto tree = SyntaxTree::parseText(text,
                                      TextPreprocessingState::Preprocessed,
                                      TextCompleteness::Full,
                                      opts,
                                      "fuzz.c");
    if (!tree || !tree->translationUnit())
        return 0;

    auto compilation = Compilation::create("fuzz", platOpts, inferOpts);
    auto treeRaw = tree.get();
    compilation->addSyntaxTree(std::move(tree));
    compilation->computeSemanticModel(treeRaw);

    for (const auto& d : treeRaw->diagnostics()) {
        std::ostringstream oss;
        oss << d;
    }
    (void)compilation->semanticModel(treeRaw);
    return 0;
}
