#define _POSIX_C_SOURCE 200809L
#include "compiler/lexer/lexer.h"
#include "compiler/lexer/keywords.h"
#include "compiler/arena/arena.h"
#include <ctype.h>
#include <stdbool.h>
#include <string.h>

Lexer *lexer_new(Arena *arena, const char *source, size_t length)
{
    Lexer *lexer = arena_alloc_t(arena, Lexer);
    lexer->source = source;
    lexer->length = length;
    lexer->pos = 0;
    lexer->line = 1;
    lexer->column = 1;
    lexer->line_start = 0;
    lexer->arena = arena;
    return lexer;
}

static char lexer_peek_at(Lexer *lexer, size_t offset)
{
    size_t pos = lexer->pos + offset;
    if (pos >= lexer->length) {
        return '\0';
    }
    return lexer->source[pos];
}

static char lexer_peek(Lexer *lexer)
{
    return lexer_peek_at(lexer, 0);
}

static char lexer_peek_next(Lexer *lexer)
{
    return lexer_peek_at(lexer, 1);
}

static bool lexer_has(Lexer *lexer, const char *text, size_t length)
{
    if (lexer->pos + length > lexer->length) {
        return false;
    }
    return memcmp(lexer->source + lexer->pos, text, length) == 0;
}

static char lexer_advance(Lexer *lexer)
{
    if (lexer->pos >= lexer->length) {
        return '\0';
    }

    char c = lexer->source[lexer->pos++];
    if (c == '\n') {
        lexer->line++;
        lexer->column = 1;
        lexer->line_start = lexer->pos;
    } else {
        lexer->column++;
    }
    return c;
}

static Token make_token_at(Lexer *lexer, TokenKind kind, const char *start,
                           size_t length, size_t line, size_t column)
{
    Token token;
    token.kind = kind;
    token.start = start;
    token.length = length;
    token.line = line;
    token.column = column;
    token.offset = (size_t)(start - lexer->source);
    return token;
}

static void lexer_skip_whitespace(Lexer *lexer)
{
    for (;;) {
        char c = lexer_peek(lexer);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            lexer_advance(lexer);
            continue;
        }
        if (lexer_has(lexer, "//", 2)) {
            while (lexer_peek(lexer) != '\n' && lexer_peek(lexer) != '\0') {
                lexer_advance(lexer);
            }
            continue;
        }
        if (lexer_has(lexer, "/*", 2)) {
            lexer_advance(lexer);
            lexer_advance(lexer);
            while (lexer->pos < lexer->length && !lexer_has(lexer, "*/", 2)) {
                lexer_advance(lexer);
            }
            if (lexer_has(lexer, "*/", 2)) {
                lexer_advance(lexer);
                lexer_advance(lexer);
            }
            continue;
        }
        return;
    }
}

static Token scan_number(Lexer *lexer, size_t line, size_t column)
{
    const char *start = lexer->source + lexer->pos - 1;
    bool is_float = false;

    while (isdigit((unsigned char)lexer_peek(lexer))) {
        lexer_advance(lexer);
    }
    if (lexer_peek(lexer) == '.' &&
        isdigit((unsigned char)lexer_peek_next(lexer))) {
        is_float = true;
        lexer_advance(lexer);
        while (isdigit((unsigned char)lexer_peek(lexer))) {
            lexer_advance(lexer);
        }
    }
    if (lexer_peek(lexer) == 'e' || lexer_peek(lexer) == 'E') {
        size_t offset = 1;
        if (lexer_peek_at(lexer, 1) == '+' || lexer_peek_at(lexer, 1) == '-') {
            offset = 2;
        }
        if (isdigit((unsigned char)lexer_peek_at(lexer, offset))) {
            is_float = true;
            for (size_t i = 0; i < offset; i++) {
                lexer_advance(lexer);
            }
            while (isdigit((unsigned char)lexer_peek(lexer))) {
                lexer_advance(lexer);
            }
        }
    }
    if (lexer_peek(lexer) == 'f' || lexer_peek(lexer) == 'F') {
        is_float = true;
        lexer_advance(lexer);
    } else if (lexer_peek(lexer) == 'l' || lexer_peek(lexer) == 'L') {
        lexer_advance(lexer);
    }

    size_t length = (size_t)(lexer->source + lexer->pos - start);
    return make_token_at(lexer, is_float ? TOKEN_FLOAT_LIT : TOKEN_INT_LIT,
                         start, length, line, column);
}

static Token scan_string(Lexer *lexer, size_t line, size_t column)
{
    const char *start = lexer->source + lexer->pos - 1;
    for (;;) {
        char c = lexer_peek(lexer);
        if (c == '\0' || c == '\n') {
            return make_token_at(lexer, TOKEN_ERROR, start,
                                 (size_t)(lexer->source + lexer->pos - start),
                                 line, column);
        }
        if (c == '"') {
            lexer_advance(lexer);
            break;
        }
        if (c == '\\') {
            lexer_advance(lexer);
            if (lexer_peek(lexer) == '\0' || lexer_peek(lexer) == '\n') {
                return make_token_at(lexer, TOKEN_ERROR, start,
                                     (size_t)(lexer->source + lexer->pos - start),
                                     line, column);
            }
        }
        lexer_advance(lexer);
    }
    size_t length = (size_t)(lexer->source + lexer->pos - start);
    return make_token_at(lexer, TOKEN_STRING_LIT, start, length, line, column);
}

static Token scan_char(Lexer *lexer, size_t line, size_t column)
{
    const char *start = lexer->source + lexer->pos - 1;
    for (;;) {
        char c = lexer_peek(lexer);
        if (c == '\0' || c == '\n') {
            return make_token_at(lexer, TOKEN_ERROR, start,
                                 (size_t)(lexer->source + lexer->pos - start),
                                 line, column);
        }
        if (c == '\'') {
            lexer_advance(lexer);
            break;
        }
        if (c == '\\') {
            lexer_advance(lexer);
            if (lexer_peek(lexer) == '\0' || lexer_peek(lexer) == '\n') {
                return make_token_at(lexer, TOKEN_ERROR, start,
                                     (size_t)(lexer->source + lexer->pos - start),
                                     line, column);
            }
        }
        lexer_advance(lexer);
    }
    size_t length = (size_t)(lexer->source + lexer->pos - start);
    return make_token_at(lexer, TOKEN_CHAR_LIT, start, length, line, column);
}

static Token scan_ident(Lexer *lexer, size_t line, size_t column)
{
    const char *start = lexer->source + lexer->pos - 1;
    while (isalnum((unsigned char)lexer_peek(lexer)) || lexer_peek(lexer) == '_') {
        lexer_advance(lexer);
    }
    size_t length = (size_t)(lexer->source + lexer->pos - start);
    TokenKind kind = keyword_lookup(start, length);
    return make_token_at(lexer, kind, start, length, line, column);
}

Token lexer_next(Lexer *lexer)
{
    lexer_skip_whitespace(lexer);

    size_t line = lexer->line;
    size_t column = lexer->column;
    if (lexer->pos >= lexer->length) {
        return make_token_at(lexer, TOKEN_EOF, lexer->source + lexer->pos, 0,
                             line, column);
    }

    size_t start_pos = lexer->pos;
    const char *start = lexer->source + start_pos;
    if (lexer_has(lexer, "×", 2)) {
        lexer_advance(lexer);
        lexer_advance(lexer);
        return make_token_at(lexer, TOKEN_STAR, start, 2, line, column);
    }
    if (lexer_has(lexer, "≠", 3)) {
        lexer_advance(lexer);
        lexer_advance(lexer);
        lexer_advance(lexer);
        return make_token_at(lexer, TOKEN_NEQ, start, 3, line, column);
    }
    char c = lexer_advance(lexer);

    switch (c) {
    case '.':
        if (lexer_peek(lexer) == '.' && lexer_peek_next(lexer) == '.') {
            lexer_advance(lexer);
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_ELLIPSIS, start, 3, line, column);
        }
        return make_token_at(lexer, TOKEN_DOT, start, 1, line, column);
    case ',': return make_token_at(lexer, TOKEN_COMMA, start, 1, line, column);
    case ';': return make_token_at(lexer, TOKEN_SEMICOLON, start, 1, line, column);
    case ':': return make_token_at(lexer, TOKEN_COLON, start, 1, line, column);
    case '(': return make_token_at(lexer, TOKEN_LPAREN, start, 1, line, column);
    case ')': return make_token_at(lexer, TOKEN_RPAREN, start, 1, line, column);
    case '{': return make_token_at(lexer, TOKEN_LBRACE, start, 1, line, column);
    case '}': return make_token_at(lexer, TOKEN_RBRACE, start, 1, line, column);
    case '[': return make_token_at(lexer, TOKEN_LBRACKET, start, 1, line, column);
    case ']': return make_token_at(lexer, TOKEN_RBRACKET, start, 1, line, column);
    case '?': return make_token_at(lexer, TOKEN_QUESTION, start, 1, line, column);
    case '#': return make_token_at(lexer, TOKEN_HASH, start, 1, line, column);
    case '~': return make_token_at(lexer, TOKEN_BIT_NOT, start, 1, line, column);
    case '"': return scan_string(lexer, line, column);
    case '\'': return scan_char(lexer, line, column);
    case '&':
        if (lexer_peek(lexer) == '&') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_AND, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_BIT_AND_ASSIGN, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_AMPERSAND, start, 1, line, column);
    case '|':
        if (lexer_peek(lexer) == '|') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_OR, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_BIT_OR_ASSIGN, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_BIT_OR, start, 1, line, column);
    case '^':
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_BIT_XOR_ASSIGN, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_BIT_XOR, start, 1, line, column);
    case '!':
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_NEQ, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_NOT, start, 1, line, column);
    case '=':
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_EQ, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '>') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_ARROW, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_ASSIGN, start, 1, line, column);
    case '<':
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_LE, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '<') {
            lexer_advance(lexer);
            if (lexer_peek(lexer) == '=') {
                lexer_advance(lexer);
                return make_token_at(lexer, TOKEN_LSHIFT_ASSIGN, start, 3, line, column);
            }
            return make_token_at(lexer, TOKEN_LSHIFT, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_LT, start, 1, line, column);
    case '>':
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_GE, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '>') {
            lexer_advance(lexer);
            if (lexer_peek(lexer) == '=') {
                lexer_advance(lexer);
                return make_token_at(lexer, TOKEN_RSHIFT_ASSIGN, start, 3, line, column);
            }
            return make_token_at(lexer, TOKEN_RSHIFT, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_GT, start, 1, line, column);
    case '+':
        if (lexer_peek(lexer) == '+') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_INC, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_PLUS_ASSIGN, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_PLUS, start, 1, line, column);
    case '-':
        if (lexer_peek(lexer) == '-') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_DEC, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_MINUS_ASSIGN, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '>') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_ARROW, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_MINUS, start, 1, line, column);
    case '*':
        if (lexer_peek(lexer) == '*') {
            lexer_advance(lexer);
            if (lexer_peek(lexer) == '=') {
                lexer_advance(lexer);
                return make_token_at(lexer, TOKEN_POW_ASSIGN, start, 3, line, column);
            }
            return make_token_at(lexer, TOKEN_POW, start, 2, line, column);
        }
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_STAR_ASSIGN, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_STAR, start, 1, line, column);
    case '/':
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_SLASH_ASSIGN, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_SLASH, start, 1, line, column);
    case '%':
        if (lexer_peek(lexer) == '=') {
            lexer_advance(lexer);
            return make_token_at(lexer, TOKEN_PERCENT_ASSIGN, start, 2, line, column);
        }
        return make_token_at(lexer, TOKEN_PERCENT, start, 1, line, column);
    default:
        break;
    }

    if (isdigit((unsigned char)c)) {
        return scan_number(lexer, line, column);
    }
    if (isalpha((unsigned char)c) || c == '_') {
        return scan_ident(lexer, line, column);
    }
    return make_token_at(lexer, TOKEN_ERROR, start, 1, line, column);
}

void lexer_free(Lexer *lexer)
{
    (void)lexer;
}
