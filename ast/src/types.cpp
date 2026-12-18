#include "ast/types.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace ast::types {

namespace {

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

uint8_t decode_escape(std::string_view &sv) {
    if (sv.empty()) return 0;
    char c = sv.front();
    sv.remove_prefix(1);
    switch (c) {
    case 'n': return '\n';
    case 't': return '\t';
    case 'r': return '\r';
    case 'a': return '\a';
    case 'b': return '\b';
    case 'f': return '\f';
    case 'v': return '\v';
    case '\\': return '\\';
    case '\'': return '\'';
    case '"': return '"';
    case '?': return '?';
    case '0': return '\0';
    case 'x': {
        unsigned v = 0;
        while (!sv.empty() && hex_digit(sv.front()) >= 0) {
            v = v * 16u + hex_digit(sv.front());
            sv.remove_prefix(1);
        }
        return v;
    }
    default:
        if (c >= '0' && c <= '7') {
            unsigned v = c - '0';
            for (int i = 0;
                 i < 2 && !sv.empty() && sv.front() >= '0' && sv.front() <= '7';
                 ++i) {
                v = v * 8u + sv.front() - '0';
                sv.remove_prefix(1);
            }
            return v;
        }
        return c;
    }
}

Literal from_char(std::string_view sv) {
    if (sv.size() >= 2 && sv.front() == '\'' && sv.back() == '\'')
        sv = sv.substr(1, sv.size() - 2);
    if (sv.empty()) throw std::runtime_error("empty character literal");

    unsigned char value = 0;
    if (sv.front() == '\\') {
        sv.remove_prefix(1);
        value = decode_escape(sv);
    } else {
        value = sv.front();
    }
    uint64_t raw = value;
    return Literal(raw & Literal::mask_for_size(1), 1, true);
}

Literal from_int(std::string_view sv) {
    std::string_view digits = sv;
    int base = 10;
    uint8_t size = 4;
    bool is_signed = true;

    if (digits.size() > 2 && digits[0] == '0'
        && (digits[1] == 'x' || digits[1] == 'X')) {
        base = 16;
        digits.remove_prefix(2);
    } else if (
        digits.size() > 2 && digits[0] == '0'
        && (digits[1] == 'o' || digits[1] == 'O')
    ) {
        base = 8;
        digits.remove_prefix(2);
    } else if (
        digits.size() > 2 && digits[0] == '0'
        && (digits[1] == 'b' || digits[1] == 'B')
    ) {
        base = 2;
        digits.remove_prefix(2);
    } else if (digits.size() > 1 && digits[0] == '0') {
        base = 8;
    }

    size_t suffix_start = digits.find_first_not_of("0123456789abcdefABCDEF");
    std::string_view suffix;
    if (suffix_start != std::string_view::npos) {
        suffix = digits.substr(suffix_start);
        digits = digits.substr(0, suffix_start);
    }

    bool has_u = false;
    bool has_l = false;
    bool has_s = false;
    bool has_ss = false;
    for (char c : suffix) {
        if (c == 'u' || c == 'U') has_u = true;
        else if (c == 'l' || c == 'L') has_l = true;
        else if (c == 's' || c == 'S') {
            if (has_s) has_ss = true;
            else has_s = true;
        }
    }

    if (has_s && has_l) throw std::runtime_error("invalid integer literal");

    if (has_ss) size = 1;
    else if (has_s) size = 2;
    else if (has_l) size = 8;
    else size = 4;

    is_signed = !has_u;

    uint64_t val = 0;
    auto [ptr, ec] = std::from_chars(
        digits.data(), digits.data() + digits.size(), val, base
    );
    if (ec != std::errc{}) throw std::runtime_error("invalid integer literal");

    return Literal(val & Literal::mask_for_size(size), size, is_signed);
}

} // namespace

StringLiteral::StringLiteral(std::string_view sv) {
    if (sv.size() >= 2 && sv.front() == '"' && sv.back() == '"')
        sv = sv.substr(1, sv.size() - 2);

    value.reserve(sv.size());
    while (!sv.empty()) {
        char c = sv.front();
        sv.remove_prefix(1);
        if (c == '\\') {
            value.push_back(decode_escape(sv));
        } else {
            value.push_back(c);
        }
    }
}

Literal::Literal(std::string_view sv) {
    if (sv.empty()) throw std::runtime_error("empty literal");
    if (sv.front() == '\'') *this = from_char(sv);
    else *this = from_int(sv);
}

uint64_t Literal::mask_for_size(uint8_t sz) {
    if (sz >= 8) return ~0ULL;
    return (1ULL << (sz * 8)) - 1ULL;
}

int64_t Literal::sign_extend(uint64_t v, uint8_t sz) {
    if (sz >= 8) return static_cast<int64_t>(v);
    uint64_t m = mask_for_size(sz);
    v &= m;
    uint64_t sign_bit = 1ULL << (sz * 8 - 1);
    return static_cast<int64_t>(v & sign_bit ? v | ~m : v);
}

uint64_t Literal::convert_to(
    uint64_t val,
    uint8_t from_size,
    bool from_signed,
    uint8_t to_size,
    bool to_signed
) {
    (void)to_signed;
    val &= mask_for_size(from_size);
    if (from_size < to_size && from_signed) {
        val = static_cast<uint64_t>(sign_extend(val, from_size));
    }
    return val & mask_for_size(to_size);
}

Literal Literal::convert_to(uint8_t to_size, bool to_signed) const {
    return Literal(
        convert_to(value, size, is_signed, to_size, to_signed),
        to_size,
        to_signed
    );
}

Literal Literal::apply(std::string_view op, const Literal &other) const {
    uint8_t common_size = std::max(size, other.size);
    bool common_signed;
    if (size == other.size) {
        common_signed = is_signed && other.is_signed;
    } else if (size > other.size) {
        common_signed = is_signed;
    } else {
        common_signed = other.is_signed;
    }

    uint64_t lhs =
        convert_to(value, size, is_signed, common_size, common_signed);
    uint64_t rhs = convert_to(
        other.value, other.size, other.is_signed, common_size, common_signed
    );

    int64_t lhs_s = sign_extend(lhs, common_size);
    int64_t rhs_s = sign_extend(rhs, common_size);

    auto make_int = [&](uint64_t val) {
        return Literal(
            val & mask_for_size(common_size), common_size, common_signed
        );
    };
    auto make_bool = [](bool b) { return Literal(b ? 1ULL : 0ULL, 4, true); };

    auto compare = [&](auto &&fn) {
        if (common_signed) return make_bool(fn(lhs_s, rhs_s));
        return make_bool(fn(lhs, rhs));
    };
    auto arithmetic = [&](auto &&fn) {
        if (common_signed) return make_int(fn(lhs_s, rhs_s));
        return make_int(fn(lhs, rhs));
    };

    if (op == "||") return compare([](auto a, auto b) { return a || b; });
    if (op == "&&") return compare([](auto a, auto b) { return a && b; });
    if (op == "==") return compare([](auto a, auto b) { return a == b; });
    if (op == "!=") return compare([](auto a, auto b) { return a != b; });
    if (op == "<=") return compare([](auto a, auto b) { return a <= b; });
    if (op == ">=") return compare([](auto a, auto b) { return a >= b; });
    if (op == "<") return compare([](auto a, auto b) { return a < b; });
    if (op == ">") return compare([](auto a, auto b) { return a > b; });

    if (op == "|") return arithmetic([](auto a, auto b) { return a | b; });
    if (op == "^") return arithmetic([](auto a, auto b) { return a ^ b; });
    if (op == "&") return arithmetic([](auto a, auto b) { return a & b; });
    if (op == "<<") return arithmetic([](auto a, auto b) { return a << b; });
    if (op == ">>") return arithmetic([](auto a, auto b) { return a >> b; });
    if (op == "+") return arithmetic([](auto a, auto b) { return a + b; });
    if (op == "-") return arithmetic([](auto a, auto b) { return a - b; });
    if (op == "*") return arithmetic([](auto a, auto b) { return a * b; });

    if ((op == "/" || op == "%") && rhs == 0)
        throw std::runtime_error("division by zero");

    if (op == "/") return arithmetic([](auto a, auto b) { return a / b; });
    if (op == "%") return arithmetic([](auto a, auto b) { return a % b; });

    throw std::runtime_error("invalid binary operation");
}

Literal Literal::apply(std::string_view op) const {
    uint64_t rhs = value;
    int64_t rhs_s = sign_extend(rhs, size);

    auto make_int = [&](uint64_t val) {
        return Literal(val & mask_for_size(size), size, is_signed);
    };
    auto make_bool = [](bool b) { return Literal(b ? 1ULL : 0ULL, 4, true); };

    auto negate = [&](auto v) { return make_int(-v); };
    auto bit_not = [&](auto v) { return make_int(~v); };
    auto log_not = [&](auto v) { return make_bool(!v); };

    if (op == "-") return is_signed ? negate(rhs_s) : negate(rhs);
    if (op == "~") return is_signed ? bit_not(rhs_s) : bit_not(rhs);
    if (op == "!") return is_signed ? log_not(rhs_s) : log_not(rhs);

    throw std::runtime_error("invalid unary operation");
}

} // namespace ast::types
