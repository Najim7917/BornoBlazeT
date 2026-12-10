// BornoBlaze suggestion-generation logic, extracted verbatim from the original engine.
// Included by bornoblaze_fixed__8_.cpp after phoneticrules.h.
#pragma once

// ============================================================
// 5. SUGGESTION ENGINE (ZERO-COPY STRING_VIEW DISPATCH)
// ============================================================

struct Suggestion {
    std::string text;
    std::string reason;
};

class SuggestionEngine {
public:
    explicit SuggestionEngine(const Transliterator& transliterator)
        : transliterator_(transliterator) {}

    [[nodiscard]] std::vector<Suggestion> generate(
        std::string_view input,
        ThreadPool& workers
    ) const {
        // Safe zero-copy view: all futures complete (.get()) before generate() returns.
        auto combinedFuture = workers.submit([this, input] {
            return Transliterator::convert(
                input, ConversionMode::CombinedVowels
            );
        });

        auto oKarFuture = workers.submit([this, input] {
            return Transliterator::convert(
                input, ConversionMode::LowercaseOKar
            );
        });

        auto emDashFuture = workers.submit([this, input] {
            return Transliterator::convert(
                input, ConversionMode::EmDash
            );
        });

        const std::string primary = Transliterator::convert(input);
        std::vector<Suggestion> result;
        result.reserve(3);

        auto addUnique = [&](std::string value, std::string reason) {
            if (value.empty() || value == primary) return;

            const auto found = std::find_if(
                result.begin(), result.end(),
                [&](const Suggestion& item) { return item.text == value; }
            );

            if (found == result.end()) {
                result.push_back({std::move(value), std::move(reason)});
            }
        };

        addUnique(combinedFuture.get(), "combined oi/ou vowel");
        addUnique(oKarFuture.get(), "o-kar alternative");
        addUnique(emDashFuture.get(), "em dash alternative");

        return result;
    }

private:
    [[maybe_unused]] const Transliterator& transliterator_;
};
