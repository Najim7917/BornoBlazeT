// BornoBlaze phonetic/transliteration logic, extracted verbatim from the original engine.
// Included by BornoBlaze_fixed__8_.cpp after BornoBlaze_Rules.h.
#pragma once

// ============================================================
// 4. TRANSLITERATOR
// ============================================================

class Transliterator {
public:
    [[nodiscard]] static std::string convert(
        std::string_view input,
        ConversionMode mode = ConversionMode::Primary
    ) {
        std::string output;
        output.reserve(input.size() * 6 + 16);

        // A consonant can accept a vowel sign or a following halant.
        bool pendingConsonant = false;
        bool previousWasVowel = false;
        bool previousGeminate = false;
        bool suppressedHalantForPunctuation = false;
        std::size_t sameRun = 0;
        std::string_view lastConsonantKey;

        auto resetState = [&] {
            pendingConsonant = false;
            previousWasVowel = false;
            previousGeminate = false;
            suppressedHalantForPunctuation = false;
            sameRun = 0;
            lastConsonantKey = {};
        };

        auto appendIndependentVowel = [&](std::string_view glyph) {
            output.append(glyph);
            pendingConsonant = false;
            previousWasVowel = true;
            previousGeminate = false;
            suppressedHalantForPunctuation = false;
            sameRun = 0;
            lastConsonantKey = {};
        };

        auto appendVowelKar = [&](std::string_view kar) {
            output.append(kar);
            pendingConsonant = false;
            previousWasVowel = true;
            previousGeminate = false;
            suppressedHalantForPunctuation = false;
            sameRun = 0;
            lastConsonantKey = {};
        };

        auto appendConsonant = [&](
            std::string_view key,
            std::string_view glyph
        ) {
            const bool sameAsPrevious =
                pendingConsonant && !lastConsonantKey.empty()
                && lastConsonantKey == key;

            // After a completed identical pair, the next consonant starts
            // a fresh group. It must not join the second letter of that pair.
            const bool pairAlreadyCompleted = pendingConsonant && previousGeminate;

            const bool canAddHalant =
                pendingConsonant
                && !pairAlreadyCompleted
                && !suppressedHalantForPunctuation;

            if (canAddHalant) {
                output.append("্");
            }

            // Pairing is counted in groups of two:
            // n  -> ন
            // nn -> ন্ন
            // nnn -> ন্নন
            // nnnn -> ন্নন্ন
            if (pairAlreadyCompleted) {
                sameRun = 1;
            } else if (sameAsPrevious) {
                ++sameRun;
            } else {
                sameRun = 1;
            }

            previousGeminate = (sameRun >= 2);
            lastConsonantKey = key;
            output.append(glyph);
            pendingConsonant = true;
            previousWasVowel = false;
            suppressedHalantForPunctuation = false;
        };

        auto appendYya = [&] {
            output.append("য়");
            // Treat য় as a consonant for a following vowel sign.
            pendingConsonant = true;
            previousWasVowel = false;
            previousGeminate = false;
            sameRun = 0;
            lastConsonantKey = {};
        };

        for (std::size_t i = 0; i < input.size();) {
            const std::string_view rest = input.substr(i);

            // ------------------------------------------------
            // Special signs
            // ------------------------------------------------

            if (MappingTable::startsWith(rest, "ng")) {
                // Before a vowel, ng is the conjunct ঙ্গ and can take a kar:
                // bongo -> বঙ্গ, vanga -> ভাঙ্গা. Else keep the anusvara rule.
                if (rest.size() > 2
                    && MappingTable::startsWithVowel(rest.substr(2))) {
                    appendConsonant("ng", "ঙ্গ");
                } else {
                    output.append("ং");
                    resetState();
                }
                i += 2;
                continue;
            }

            if (input[i] == '^') {
                output.append("ঁ");
                resetState();
                ++i;
                continue;
            }

            if (input[i] == '|') {
                output.append("ঃ");
                resetState();
                ++i;
                continue;
            }

            // `` = non-joiner halant; ` = regular halant.
            if (MappingTable::startsWith(rest, "``")) {
                output.append("্‌");
                resetState();
                i += 2;
                continue;
            }

            if (input[i] == '`') {
                output.append("্");
                resetState();
                ++i;
                continue;
            }

            // Quotes are visible joiners, not phonetic word boundaries.
            // Preserve the consonant/vowel state across both quote styles.
            if (input[i] == '\'' || input[i] == '"') {
                output.push_back(input[i]);
                if (pendingConsonant) {
                    suppressedHalantForPunctuation = true;
                }
                ++i;
                continue;
            }

            // A hyphen remains visible, but does not force a halant
            // between consonants on its two sides.
            if (input[i] == '-') {
                output.append(mode == ConversionMode::EmDash ? "—" : "-");
                if (pendingConsonant) {
                    suppressedHalantForPunctuation = true;
                } else {
                    resetState();
                }
                ++i;
                continue;
            }

            // ------------------------------------------------
            // Y rules:
            //   y at word start / after vowel / after kar = য়
            //   y after a consonant = য-ফলা (্য)
            // ------------------------------------------------
            if (input[i] == 'y') {
                if (pendingConsonant) {
                    output.append("্য");
                    // Keep the consonant state so kya -> ক্যা.
                    previousWasVowel = false;
                    previousGeminate = false;
                    sameRun = 0;
                    lastConsonantKey = {};
                } else {
                    // Covers word-start y and y after independent vowel/kar.
                    // previousWasVowel is retained as explicit state for clarity.
                    (void)previousWasVowel;
                    appendYya();
                }
                ++i;
                continue;
            }

            // ------------------------------------------------
            // W rule: w after consonant is ব, otherwise ও.
            // ------------------------------------------------
            if (input[i] == 'w' && pendingConsonant) {
                appendConsonant("b", "ব");
                ++i;
                continue;
            }

            // ------------------------------------------------
            // Long vowels / diphthongs
            // ------------------------------------------------
            if (MappingTable::startsWith(rest, "rri")
                || MappingTable::startsWith(rest, "RRI")) {
                if (pendingConsonant) {
                    appendVowelKar("ৃ");
                } else {
                    appendIndependentVowel("ঋ");
                }
                i += 3;
                continue;
            }

            if (MappingTable::startsWith(rest, "OI")) {
                if (pendingConsonant) appendVowelKar("ৈ");
                else appendIndependentVowel("ঐ");
                i += 2;
                continue;
            }

            if (MappingTable::startsWith(rest, "OU")) {
                if (pendingConsonant) appendVowelKar("ৌ");
                else appendIndependentVowel("ঔ");
                i += 2;
                continue;
            }

            if (MappingTable::startsWith(rest, "Oi")) {
                if (pendingConsonant) appendVowelKar("ৈ");
                else appendIndependentVowel("ঐ");
                i += 2;
                continue;
            }

            // Lowercase oi/ou after a consonant:
            // primary koi -> কই; suggestions কৈ and কোই.
            if (pendingConsonant && MappingTable::startsWith(rest, "oi")) {
                if (mode == ConversionMode::CombinedVowels) {
                    appendVowelKar("ৈ");
                    i += 2;
                } else if (mode == ConversionMode::LowercaseOKar) {
                    appendVowelKar("ো");
                    ++i; // Process i as an independent vowel next.
                } else {
                    // Consume only o; the following i becomes independent ই.
                    pendingConsonant = false;
                    previousWasVowel = true;
                    ++i;
                }
                continue;
            }

            if (pendingConsonant && MappingTable::startsWith(rest, "ou")) {
                if (mode == ConversionMode::CombinedVowels) {
                    appendVowelKar("ৌ");
                    i += 2;
                } else if (mode == ConversionMode::LowercaseOKar) {
                    appendVowelKar("ো");
                    ++i; // Process u as an independent vowel next.
                } else {
                    pendingConsonant = false;
                    previousWasVowel = true;
                    ++i;
                }
                continue;
            }

            // Independent lowercase oi/ou at word start or after a vowel.
            if (!pendingConsonant && MappingTable::startsWith(rest, "oi")) {
                appendIndependentVowel("ঐ");
                i += 2;
                continue;
            }

            if (!pendingConsonant && MappingTable::startsWith(rest, "ou")) {
                appendIndependentVowel("ঔ");
                i += 2;
                continue;
            }

            // ------------------------------------------------
            // O rules
            // O = ো after consonant; ও otherwise.
            // o after consonant is a boundary in primary mode;
            // alternative mode can make it ো.
            // ------------------------------------------------
            if (input[i] == 'O') {
                if (pendingConsonant) appendVowelKar("ো");
                else appendIndependentVowel("ও");
                ++i;
                continue;
            }

            if (input[i] == 'o') {
                if (pendingConsonant) {
                    if (mode == ConversionMode::LowercaseOKar) {
                        appendVowelKar("ো");
                    } else {
                        // koi -> কই and kok -> কক in primary mode.
                        pendingConsonant = false;
                        previousWasVowel = true;
                    }
                } else {
                    appendIndependentVowel("অ");
                }
                ++i;
                continue;
            }

            // ------------------------------------------------
            // Consonants: longest key wins (kh before k, etc.).
            // ------------------------------------------------
            if (const Token* consonant = MappingTable::matchConsonant(rest)) {
                appendConsonant(consonant->key, consonant->value);
                i += consonant->key.size();
                continue;
            }

            // ------------------------------------------------
            // Single vowels
            // ------------------------------------------------
            if (const Token* vowel = MappingTable::matchVowel(rest)) {
                const std::string_view kar = MappingTable::vowelKar(vowel->key);

                if (pendingConsonant && !kar.empty()) {
                    appendVowelKar(kar);
                } else {
                    appendIndependentVowel(vowel->value);
                }

                i += vowel->key.size();
                continue;
            }

            // ------------------------------------------------
            // Digits 0-9 -> Bangla digits; '.' -> dari (।).
            // ------------------------------------------------
            if (input[i] >= '0' && input[i] <= '9') {
                output.append(MappingTable::banglaDigits[input[i] - '0']);
                resetState();
                ++i;
                continue;
            }

            if (input[i] == '.') {
                output.append(MappingTable::dari);
                resetState();
                ++i;
                continue;
            }

            // ------------------------------------------------
            // Whitespace / punctuation / unknown characters.
            // ------------------------------------------------
            output.push_back(input[i]);
            resetState();

            ++i;
        }

        return output;
    }
};

