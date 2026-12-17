#pragma once


namespace ppp {


inline bool is_nondigit(char c) { return (c >= 97 && c <= 122) || (c >= 65 && c <= 90) || c == 95; }
inline bool is_digit(char c) { return c >= '0' && c <= '9'; }
inline bool is_nonzero_digit(char c) { return c >= '1' && c <= '9'; }
inline bool is_binary_digit(char c) { return c == '0' || c == '1'; }
inline bool is_octal_digit(char c) { return c >= '0' && c <= '7'; }
inline bool is_hex_digit(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
inline bool is_sign(char ch) { return ch == '+' || ch == '-'; }

inline bool is_alpha(char c) { return (c >= 'a' && c <='z') || (c >= 'A' && c <= 'Z'); }
inline bool is_space(int c) { return c == ' ' || c == '\t' || c == '\v' || c == '\f'; }


}
