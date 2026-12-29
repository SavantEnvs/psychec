// Parse C text with the front-end's public entry point. The first 4 bytes select the options
// (dialect, disambiguation mode, completeness, syntax category); the rest is the C source.
// Disambiguation modes other than None run the Reparser/Disambiguator
// (the code fixed by upstream commit 547d628759).
#include "C/parser/ParseOptions.h"
#include "C/parser/LanguageDialect.h"
#include "C/parser/TextCompleteness.h"
#include "C/parser/TextPreprocessingState.h"
#include "C/syntax/SyntaxNamePrinter.h"
#include "C/syntax/SyntaxTree.h"
#include "C/syntax/SyntaxWriterDOTFormat.h"

#include <cstdint>
#include <cstddef>
#include <sstream>
#include <string>

using namespace psy;
using namespace psy::C;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    // The options header is this harness' own input format: 4 bytes, then the text.
    if (size < 4)
        return -1;

    static const LanguageDialect::Std stds[] = {
        LanguageDialect::Std::C89_90, LanguageDialect::Std::C99,
        LanguageDialect::Std::C11, LanguageDialect::Std::C17_18 };
    static const ParseOptions::DisambiguationMode modes[] = {
        ParseOptions::DisambiguationMode::None,
        ParseOptions::DisambiguationMode::Algorithmic,
        ParseOptions::DisambiguationMode::Heuristic,
        ParseOptions::DisambiguationMode::AlgorithmicAndHeuristic };
    static const TextCompleteness completeness[] = {
        TextCompleteness::Unknown, TextCompleteness::Full, TextCompleteness::Fragment };
    static const SyntaxTree::SyntaxCategory cats[] = {
        SyntaxTree::SyntaxCategory::Any, SyntaxTree::SyntaxCategory::Declarations,
        SyntaxTree::SyntaxCategory::Expressions, SyntaxTree::SyntaxCategory::Statements };

    ParseOptions opts{ LanguageDialect(stds[data[0] & 3]) };
    opts.setDisambiguationMode(modes[(data[0] >> 2) & 3]);
    auto compl_ = completeness[(data[1] & 0x7f) % 3];
    auto cat = cats[data[2] & 3];
    unsigned out = data[3] & 3;

    std::string text(reinterpret_cast<const char*>(data) + 4, size - 4);
    auto tree = SyntaxTree::parseText(text,
                                      TextPreprocessingState::Unknown,
                                      compl_,
                                      opts,
                                      "",
                                      cat);
    if (!tree)
        return 0;

    for (const auto& d : tree->diagnostics()) {
        std::ostringstream oss;
        oss << d;
    }

    auto root = tree->rootNode();
    if (!root)
        return 0;

    std::ostringstream oss;
    if (out == 1) {
        SyntaxNamePrinter printer(tree.get());
        printer.print(root, SyntaxNamePrinter::Style::Decorated, oss);
    }
    else if (out == 2) {
        SyntaxNamePrinter printer(tree.get());
        printer.print(root, SyntaxNamePrinter::Style::Plain, oss);
    }
    else if (out == 3) {
        SyntaxWriterDOTFormat writer(tree.get());
        writer.write(root, "", oss);
    }
    return 0;
}
