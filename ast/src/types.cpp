#include "ast/types.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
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
    Literal result(raw & Literal::mask_for_size(1), 1, true);
    result.is_char = true;
    result.raw_value = raw;
    return result;
}

Literal from_int(std::string_view sv) {
    std::string_view digits = sv;
    int base = 10;
    const bool has_prefix = digits.size() > 2 && digits[0] == '0';

    if (has_prefix && (digits[1] == 'x' || digits[1] == 'X')) {
        base = 16;
        digits.remove_prefix(2);
    } else if (has_prefix && (digits[1] == 'o' || digits[1] == 'O')) {
        base = 8;
        digits.remove_prefix(2);
    } else if (has_prefix && (digits[1] == 'b' || digits[1] == 'B')) {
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
    int s_count = 0;
    for (char c : suffix) {
        if (c == 'u' || c == 'U') has_u = true;
        else if (c == 'l' || c == 'L') has_l = true;
        else if (c == 's' || c == 'S') ++s_count;
    }

    if ((s_count > 0 && has_l) || s_count > 2)
        throw std::runtime_error("invalid integer literal");

    uint64_t val = 0;
    bool overflow = false;
    auto [ptr, ec] = std::from_chars(
        digits.data(), digits.data() + digits.size(), val, base
    );
    if (ec == std::errc::result_out_of_range) {
        overflow = true;
        val = 0;
    } else if (ec != std::errc{} || ptr != digits.data() + digits.size()) {
        throw std::runtime_error("invalid integer literal");
    }

    uint8_t size = 4;
    bool is_signed = true;
    const bool unsuffixed = suffix.empty();

    if (unsuffixed) {
        if (base == 10) {
            if (val <= static_cast<uint64_t>(INT32_MAX)) {
                size = 4;
                is_signed = true;
            } else if (val <= static_cast<uint64_t>(INT64_MAX)) {
                size = 8;
                is_signed = true;
            } else {
                size = 8;
                is_signed = false;
            }
        } else {
            if (val <= static_cast<uint64_t>(INT32_MAX)) {
                size = 4;
                is_signed = true;
            } else if (val <= UINT32_MAX) {
                size = 4;
                is_signed = false;
            } else if (val <= static_cast<uint64_t>(INT64_MAX)) {
                size = 8;
                is_signed = true;
            } else {
                size = 8;
                is_signed = false;
            }
        }
    } else {
        if (s_count == 2) size = 1;
        else if (s_count == 1) size = 2;
        else if (has_l) size = 8;
        else size = 4;
        is_signed = !has_u;
    }

    if (!overflow) {
        if (is_signed) {
            uint64_t max_value = size >= 8 ? static_cast<uint64_t>(INT64_MAX)
                                           : (1ULL << (size * 8 - 1)) - 1ULL;
            if (val > max_value) overflow = true;
        } else if (val > Literal::mask_for_size(size)) {
            overflow = true;
        }
    }

    Literal result(
        overflow ? 0 : (val & Literal::mask_for_size(size)), size, is_signed
    );
    result.unsuffixed = unsuffixed;
    result.out_of_range = overflow;
    result.raw_value = val;
    return result;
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

bool Literal::is_safely_convertible(uint8_t o_size, bool o_signed) const {
    unsigned bits = o_size * 8u;
    if (o_signed) {
        __int128 max_value = (__int128{1} << (bits - 1)) - 1;
        __int128 min_value = -(__int128{1} << (bits - 1));
        __int128 actual = is_signed ? sign_extend(value, size) : value;
        return actual >= min_value && actual <= max_value;
    }
    if (is_signed && sign_extend(value, size) < 0) return false;
    uint64_t max_value = bits >= 64 ? ~0ULL : ((uint64_t)1 << bits) - 1ULL;
    uint64_t actual = value & mask_for_size(size);
    return actual <= max_value;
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
        val = sign_extend(val, from_size);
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
    auto make_bool = [](bool b) {
        Literal result(b ? 1ULL : 0ULL, 4, true);
        return result;
    };

    bool is_shift_op = (op == "<<" || op == ">>");
    bool is_bitwise_op = (op == "&" || op == "|" || op == "^");

    uint8_t result_size = std::max(size, other.size);
    bool result_signed;
    if (size == other.size) result_signed = is_signed && other.is_signed;
    else if (size > other.size) result_signed = is_signed;
    else result_signed = other.is_signed;

    if (is_shift_op || is_bitwise_op) {
        result_size = size;
        result_signed = is_signed;
    }

    uint64_t lhs =
        convert_to(value, size, is_signed, result_size, result_signed);
    uint64_t rhs = convert_to(
        other.value, other.size, other.is_signed, result_size, result_signed
    );

    int64_t lhs_s = sign_extend(lhs, result_size);
    int64_t rhs_s = sign_extend(rhs, result_size);

    auto make_int = [&](uint64_t val) {
        Literal result(
            val & mask_for_size(result_size), result_size, result_signed
        );
        result.unsuffixed = unsuffixed && other.unsuffixed;
        return result;
    };

    auto compare = [&](auto &&fn) {
        if (result_signed) return make_bool(fn(lhs_s, rhs_s));
        return make_bool(fn(lhs, rhs));
    };
    auto arithmetic = [&](auto &&fn) {
        if (result_signed) return make_int(fn(lhs_s, rhs_s));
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

    if (is_bitwise_op) {
        uint64_t result = 0;
        if (op == "|") result = lhs | rhs;
        else if (op == "^") result = lhs ^ rhs;
        else result = lhs & rhs;
        return make_int(result);
    }

    if (is_shift_op) {
        uint64_t left_bits = value & mask_for_size(size);
        uint64_t shift = other.value & mask_for_size(other.size);
        unsigned width = (unsigned)size * 8u;
        if (shift >= width) {
            if (!is_signed) {
                Literal result(0, size, false);
                result.unsuffixed = unsuffixed && other.unsuffixed;
                return result;
            }
            bool negative = sign_extend(left_bits, size) < 0;
            Literal result(negative ? mask_for_size(size) : 0ULL, size, true);
            result.unsuffixed = unsuffixed && other.unsuffixed;
            return result;
        }
        if (op == ">>") {
            uint64_t result_bits;
            if (is_signed) {
                int64_t sv = sign_extend(left_bits, size);
                result_bits =
                    static_cast<uint64_t>(sv >> shift) & mask_for_size(size);
            } else {
                result_bits = left_bits >> shift;
            }
            Literal result(result_bits, size, is_signed);
            result.unsuffixed = unsuffixed && other.unsuffixed;
            return result;
        }
        if (is_signed) {
            __int128 sv = sign_extend(left_bits, size);
            __int128 exact = sv * (static_cast<__int128>(1) << shift);
            __int128 min_value = -(static_cast<__int128>(1) << (size * 8 - 1));
            __int128 max_value =
                (static_cast<__int128>(1) << (size * 8 - 1)) - 1;
            if (exact < min_value || exact > max_value)
                throw std::runtime_error("shift overflow");
            Literal result(
                static_cast<uint64_t>(exact) & mask_for_size(size), size, true
            );
            result.unsuffixed = unsuffixed && other.unsuffixed;
            return result;
        }
        __uint128_t exact = static_cast<__uint128_t>(left_bits)
                          * (static_cast<__uint128_t>(1) << shift);
        if (exact > mask_for_size(size))
            throw std::runtime_error("shift overflow");
        Literal result(
            static_cast<uint64_t>(exact) & mask_for_size(size), size, false
        );
        result.unsuffixed = unsuffixed && other.unsuffixed;
        return result;
    }

    if (op == "/" || op == "%") {
        if (rhs == 0) throw std::runtime_error("division by zero");
        if (result_signed) {
            __int128 min_value =
                -(static_cast<__int128>(1) << (result_size * 8 - 1));
            if (static_cast<__int128>(lhs_s) == min_value && rhs_s == -1)
                throw std::runtime_error("signed overflow");
        }
    }

    if (op == "+" || op == "-" || op == "*" || op == "/" || op == "%") {
        if (result_signed) {
            __int128 a = lhs_s;
            __int128 b = rhs_s;
            __int128 exact = 0;
            if (op == "+") exact = a + b;
            else if (op == "-") exact = a - b;
            else if (op == "*") exact = a * b;
            else if (op == "/") exact = a / b;
            else exact = a % b;
            __int128 min_value =
                -(static_cast<__int128>(1) << (result_size * 8 - 1));
            __int128 max_value =
                (static_cast<__int128>(1) << (result_size * 8 - 1)) - 1;
            if (exact < min_value || exact > max_value)
                throw std::runtime_error("signed overflow");
            return make_int(static_cast<uint64_t>(exact));
        }
        __uint128_t a = lhs;
        __uint128_t b = rhs;
        __uint128_t exact = 0;
        if (op == "+") exact = a + b;
        else if (op == "-") exact = a - b;
        else if (op == "*") exact = a * b;
        else if (op == "/") exact = a / b;
        else exact = a % b;
        return make_int(static_cast<uint64_t>(exact));
    }

    throw std::runtime_error("invalid binary operation");
}

Literal Literal::apply(std::string_view op) const {
    uint64_t rhs = value & mask_for_size(size);
    auto make_bool = [](bool b) { return Literal(b ? 1ULL : 0ULL, 4, true); };

    if (op == "!") { return make_bool(rhs == 0); }

    auto make_int = [&](uint64_t val) {
        Literal result(val & mask_for_size(size), size, is_signed);
        result.unsuffixed = unsuffixed;
        return result;
    };

    if (op == "~") return make_int(~rhs);

    if (op == "-") {
        if (is_signed) {
            __int128 sv = sign_extend(rhs, size);
            __int128 exact = -sv;
            __int128 min_value = -(static_cast<__int128>(1) << (size * 8 - 1));
            __int128 max_value =
                (static_cast<__int128>(1) << (size * 8 - 1)) - 1;
            if (exact < min_value || exact > max_value)
                throw std::runtime_error("signed overflow");
            return make_int(static_cast<uint64_t>(exact));
        }
        return make_int(0ULL - rhs);
    }

    throw std::runtime_error("invalid unary operation");
}

} // namespace ast::types
