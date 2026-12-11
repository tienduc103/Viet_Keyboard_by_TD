"""Generate native tables from the single MVP data source (UTF-8 JSON)."""
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from viet_keyboard.context import MAX_LEFT_WORDS, load_context_rules
from viet_keyboard.syllable import TONE_ROWS
from viet_keyboard.telex_inference import canonical_telex


def literal(value):
    return 'L"' + ''.join(f'\\u{ord(c):04x}' if ord(c) > 127 else
                          '\\' + c if c in '\\"' else c for c in value) + '"'


def main():
    rules = json.loads((ROOT / 'data/rules.json').read_text(encoding='utf-8'))
    words = json.loads((ROOT / 'data/dictionary.json').read_text(encoding='utf-8'))
    english = json.loads((ROOT / 'data/english.json').read_text(encoding='utf-8'))
    uppercase_codes = json.loads((ROOT / 'data/uppercase_codes.json').read_text(encoding='utf-8'))
    context_rules = load_context_rules(ROOT / 'data/context_rules.json', words, english)
    fixtures = json.loads((ROOT / 'tests/upstream_telex.json').read_text(encoding='utf-8'))
    context_fixtures = json.loads((ROOT / 'tests/context_cases.json').read_text(encoding='utf-8'))['typing']
    phonotactics = json.loads((ROOT / 'data/phonotactics.json').read_text(encoding='utf-8'))
    syllable_cases = json.loads((ROOT / 'tests/syllable_cases.json').read_text(encoding='utf-8'))
    content = ['// Generated from data/*.json; SPDX-License-Identifier: GPL-2.0-or-later',
               '#pragma once', '#include <utility>', '#include <string>', '#include <array>',
               'namespace vgdata {', 'inline const std::pair<std::wstring, std::wstring> rules[] = {']
    content += [f'    {{{literal(k)}, {literal(v)}}},' for k, v in rules.items()]
    content += ['};', 'inline const std::wstring words[] = {']
    content += [f'    {literal(word)},' for word in words]
    content += ['};', 'struct NovelCandidate { std::wstring keys, target; int frequency; };',
                'inline const NovelCandidate novelCandidates[] = {']
    content += [f'    {{{literal(canonical_telex(word))}, {literal(word)}, {frequency}}},'
                for word, frequency in words.items() if not word.isascii() and frequency >= 80]
    content += ['};', 'inline const std::wstring english[] = {']
    content += [f'    {literal(word)},' for word in english]
    content += ['};', 'inline const std::wstring uppercaseCodes[] = {']
    content += [f'    {literal(word)},' for word in uppercase_codes]
    for name, values in (('syllableOnsets', phonotactics['onsets']), ('syllableRhymes', phonotactics['rhymes']),
                         ('syllableQuRhymes', phonotactics['qu_rhymes']), ('syllableToneRows', TONE_ROWS),
                         ('syllableValidCases', syllable_cases['valid']), ('syllableInvalidCases', syllable_cases['invalid'])):
        content += ['};', f'inline const std::wstring {name}[] = {{']
        content += [f'    {literal(word)},' for word in values]
    content += ['};', f'inline constexpr size_t maxLeftWords = {MAX_LEFT_WORDS};',
                'struct ContextRule { std::wstring target; std::array<std::wstring, maxLeftWords> left; size_t length; };',
                'inline const std::pair<std::wstring, ContextRule> contextRules[] = {']
    for source, entries in context_rules.items():
        for entry in entries:
            left = ', '.join(literal(w) for w in entry.left)
            content.append(f'    {{{literal(source)}, {{{literal(entry.target)}, {{{left}}}, {len(entry.left)}}}}},')
    content += ['};', 'struct ContextFixture { std::wstring keys, expected; int method; };',
                'inline const ContextFixture contextFixtures[] = {']
    for fixture in context_fixtures:
        if not fixture['keys'].isascii():
            raise ValueError('Native typing fixtures must be ASCII keystrokes')
        content.append(f'    {{{literal(fixture["keys"])}, {literal(fixture["expected"])}, {int(fixture["method"] == "vni")}}},')
    content += ['};', '// Fixture copyright 2021 CSSlayer; GPL-2.0-or-later.',
                'inline const std::pair<std::wstring, std::wstring> fixtures[] = {']
    content += [f'    {{{literal(k)}, {literal(v)}}},' for k, v in fixtures.items()]
    content += ['};', '}']
    (ROOT / 'native/generated_data.hpp').write_text('\n'.join(content) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
