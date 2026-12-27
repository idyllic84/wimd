#pragma once
#include <string>
#include <string_view>

// Match a single named symbol, never a partial command or a formula.
inline wchar_t mathSymbol(std::wstring_view name) {
    static constexpr struct {
        std::wstring_view name;
        wchar_t glyph;
    } symbols[] = {
        {L"rightarrow", L'→'}, {L"to", L'→'}, {L"leftarrow", L'←'}, {L"gets", L'←'},
        {L"leftrightarrow", L'↔'}, {L"Rightarrow", L'⇒'}, {L"Leftarrow", L'⇐'},
        {L"Leftrightarrow", L'⇔'}, {L"longrightarrow", L'⟶'}, {L"longleftarrow", L'⟵'},
        {L"longleftrightarrow", L'⟷'}, {L"mapsto", L'↦'}, {L"uparrow", L'↑'},
        {L"downarrow", L'↓'}, {L"updownarrow", L'↕'}, {L"implies", L'⟹'}, {L"iff", L'⟺'},

        {L"alpha", L'α'}, {L"beta", L'β'}, {L"gamma", L'γ'}, {L"delta", L'δ'},
        {L"epsilon", L'ϵ'}, {L"varepsilon", L'ε'}, {L"zeta", L'ζ'}, {L"eta", L'η'},
        {L"theta", L'θ'}, {L"iota", L'ι'}, {L"kappa", L'κ'}, {L"lambda", L'λ'},
        {L"mu", L'μ'}, {L"nu", L'ν'}, {L"xi", L'ξ'}, {L"pi", L'π'},
        {L"rho", L'ρ'}, {L"sigma", L'σ'}, {L"tau", L'τ'}, {L"upsilon", L'υ'},
        {L"phi", L'ϕ'}, {L"varphi", L'φ'}, {L"chi", L'χ'}, {L"psi", L'ψ'}, {L"omega", L'ω'},
        {L"Gamma", L'Γ'}, {L"Delta", L'Δ'}, {L"Theta", L'Θ'}, {L"Lambda", L'Λ'},
        {L"Xi", L'Ξ'}, {L"Pi", L'Π'}, {L"Sigma", L'Σ'}, {L"Upsilon", L'Υ'},
        {L"Phi", L'Φ'}, {L"Psi", L'Ψ'}, {L"Omega", L'Ω'},

        {L"infty", L'∞'}, {L"pm", L'±'}, {L"mp", L'∓'}, {L"times", L'×'},
        {L"div", L'÷'}, {L"cdot", L'⋅'}, {L"approx", L'≈'}, {L"equiv", L'≡'},
        {L"le", L'≤'}, {L"leq", L'≤'}, {L"ge", L'≥'}, {L"geq", L'≥'},
        {L"ne", L'≠'}, {L"neq", L'≠'}, {L"propto", L'∝'}, {L"sum", L'∑'},
        {L"prod", L'∏'}, {L"int", L'∫'}, {L"partial", L'∂'}, {L"nabla", L'∇'},
        {L"in", L'∈'}, {L"notin", L'∉'}, {L"subset", L'⊂'}, {L"subseteq", L'⊆'},
        {L"cup", L'∪'}, {L"cap", L'∩'}, {L"emptyset", L'∅'}, {L"forall", L'∀'},
        {L"exists", L'∃'}, {L"land", L'∧'}, {L"lor", L'∨'}, {L"neg", L'¬'},
        {L"ldots", L'…'}, {L"cdots", L'⋯'}, {L"circ", L'∘'}, {L"degree", L'°'}
    };
    for (const auto& symbol : symbols)
        if (symbol.name == name) return symbol.glyph;
    return 0;
}

// Compact an already decoded ordinary Markdown text run in place. Do not
// give dollar signs special meaning in the parser: prices and unmatched
// delimiters must not suppress the surrounding Markdown formatting.
inline void replaceMathSymbols(std::wstring& text) {
    if (text.find(L'$') == text.npos) return;
    size_t written = 0;
    for (size_t i = 0; i < text.size();) {
        if (text[i] == L'$' && (i == 0 || text[i - 1] != L'$')) {
            size_t pos = text.find_first_not_of(L" \t", i + 1);
            if (pos != text.npos && text[pos] == L'\\') {
                const size_t start = ++pos;
                while (pos < text.size() && ((text[pos] >= L'a' && text[pos] <= L'z') ||
                                             (text[pos] >= L'A' && text[pos] <= L'Z'))) ++pos;
                const auto end = text.find_first_not_of(L" \t", pos);
                if (end != text.npos && text[end] == L'$' &&
                    (end + 1 == text.size() || text[end + 1] != L'$')) {
                    if (auto glyph = mathSymbol(std::wstring_view(text).substr(start, pos - start))) {
                        text[written++] = glyph;
                        i = end + 1;
                        continue;
                    }
                }
            }
        }
        text[written++] = text[i++];
    }
    text.resize(written);
}
