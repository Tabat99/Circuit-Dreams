/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* SDL rendering of the embedded font, styles, and overbars. */
#ifndef CD_FONT_RENDER_H
#define CD_FONT_RENDER_H
#include <SDL3/SDL.h>
#include "text_format.h"
#include <math.h>
#include "font_data.h"
typedef struct {
    SDL_Texture *atlas[CD_FONT_ATLASES];
} CdFont;
/* Release resources owned by the font. */
static void cd_font_destroy(CdFont *font) {
    for (unsigned i = 0; i < CD_FONT_ATLASES; i++) {
        SDL_DestroyTexture(font->atlas[i]);
        font->atlas[i] = NULL;
    }
}
/* Create or retrieve the renderer texture for the requested font atlas. */
static SDL_Texture *cd_font_texture(CdFont *font, SDL_Renderer *renderer, unsigned index) {
    if (font->atlas[index])
        return font->atlas[index];
    const CdFontAtlas *a = &cd_font_atlas[index];
    SDL_Surface *surface = SDL_CreateSurface(a->width, a->height, SDL_PIXELFORMAT_RGBA32);
    if (!surface)
        return NULL;
    if (!SDL_LockSurface(surface)) {
        SDL_DestroySurface(surface);
        return NULL;
    }
    Uint32 rgba[256];
    for (unsigned i = 0; i < 256; i++)
        rgba[i] = SDL_MapSurfaceRGBA(surface, 255, 255, 255, (Uint8)i);
    unsigned pos = 0, total = (unsigned)(a->width * a->height);
    bool valid = true;
    for (unsigned i = 0; i < a->bytes; i += 2) {
        unsigned count = a->rle[i];
        if (i + 1 >= a->bytes || count > total - pos) {
            valid = false;
            break;
        }
        Uint32 pixel = rgba[a->rle[i + 1]];
        while (count--) {
            Uint32 *row = (Uint32 *)((unsigned char *)surface->pixels +
                                     (pos / (unsigned)a->width) * surface->pitch);
            row[pos % (unsigned)a->width] = pixel;
            pos++;
        }
    }
    SDL_UnlockSurface(surface);
    if (valid && pos == total)
        font->atlas[index] = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    if (font->atlas[index]) {
        SDL_SetTextureBlendMode(font->atlas[index], SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(font->atlas[index], SDL_SCALEMODE_LINEAR);
    }
    return font->atlas[index];
}
/* Decode the next UTF-8 code point for rendering. */
static unsigned cd_font_codepoint(const unsigned char **text) {
    const unsigned char *p = *text;
    unsigned c = *p++;
    if (c < 128) {
        *text = p;
        return c;
    }
    unsigned extra = c >= 0xc2 && c <= 0xdf   ? 1
                     : c >= 0xe0 && c <= 0xef ? 2
                     : c >= 0xf0 && c <= 0xf4 ? 3
                                              : 0;
    if (!extra) {
        *text = p;
        return '?';
    }
    c &= (1u << (6 - extra)) - 1;
    for (unsigned i = 0; i < extra; i++) {
        if ((*p & 0xc0) != 0x80) {
            *text = p;
            return '?';
        }
        c = (c << 6) | (*p++ & 63);
    }
    *text = p;
    return c;
}
/* Map a Unicode code point to an embedded glyph. */
static unsigned cd_font_glyph(unsigned code) {
    if (code >= 32 && code <= 126)
        return code - 32;
    for (unsigned i = 95; i < CD_FONT_GLYPHS; i++)
        if (cd_font_codes[i] == code)
            return i;
    return '?' - 32;
}
/* Preserve the editor's eight-unit advances and original y+4 text centre.
   Sixteen-unit glyph cells leave room for antialiasing, ascenders and descenders. */
static bool cd_font_markup_text(CdFont *font, SDL_Renderer *renderer, float x, float y,
                                const char *text, int style, bool overbars) {
    float sx, sy;
    SDL_GetRenderScale(renderer, &sx, &sy);
    float desired = 13 * fabsf(sy), best = INFINITY;
    unsigned index = 0;
    for (unsigned i = 0; i < CD_FONT_ATLASES; i++) {
        float distance = fabsf(cd_font_atlas[i].px - desired);
        if (distance < best) {
            best = distance;
            index = i;
        }
    }
    SDL_Texture *texture = cd_font_texture(font, renderer, index);
    if (!texture)
        return false;
    Uint8 r, g, b, alpha;
    SDL_GetRenderDrawColor(renderer, &r, &g, &b, &alpha);
    SDL_SetTextureColorMod(texture, r, g, b);
    SDL_SetTextureAlphaMod(texture, alpha);
    const CdFontAtlas *atlas = &cd_font_atlas[index];
    float left = x;
    EdTextCursor cursor=ed_text_cursor(text,overbars);EdTextGlyph item;
    while(ed_text_next(&cursor,&item)) {
        const unsigned char *p=(const unsigned char *)item.text;
        unsigned code = cd_font_codepoint(&p);
        if (code == '\n') {
            x = left;
            y += 16;
            continue;
        }
        if (code == '\r')
            continue;
        if (code == '\t') {
            if(item.overbar)SDL_RenderLine(renderer,x,y-3,x+32,y-3);
            x += 32;
            continue;
        }
        unsigned glyph = cd_font_glyph(code);
        SDL_FRect source = {(float)(glyph % 16 * atlas->cell_w),
                            (float)(glyph / 16 * atlas->cell_h), (float)atlas->cell_w,
                            (float)atlas->cell_h};
        SDL_FRect dest = {x, y - 4, 8, 16};
        if (style & 2) {
            SDL_FColor white = {r / 255.f, g / 255.f, b / 255.f, alpha / 255.f};
            float u = source.x / (float)(atlas->cell_w * 16);
            /* Atlas height includes all glyph rows, rather than a fixed square. */
            float texture_w, texture_h;
            SDL_GetTextureSize(texture, &texture_w, &texture_h);
            u = source.x / texture_w;
            float v = source.y / texture_h, uw = source.w / texture_w, vh = source.h / texture_h;
            SDL_Vertex vertices[4] = {
                {{dest.x + 2, dest.y}, white, {u, v}},
                {{dest.x + dest.w + 2, dest.y}, white, {u + uw, v}},
                {{dest.x + dest.w - 1, dest.y + dest.h}, white, {u + uw, v + vh}},
                {{dest.x - 1, dest.y + dest.h}, white, {u, v + vh}}};
            int indices[] = {0, 1, 2, 0, 2, 3};
            SDL_RenderGeometry(renderer, texture, vertices, 4, indices, 6);
            if (style & 1) {
                for (int j = 0; j < 4; j++)
                    vertices[j].position.x += .65f;
                SDL_RenderGeometry(renderer, texture, vertices, 4, indices, 6);
            }
        } else {
            SDL_RenderTexture(renderer, texture, &source, &dest);
            if (style & 1) {
                dest.x += .65f;
                SDL_RenderTexture(renderer, texture, &source, &dest);
            }
        }
        if(item.overbar)SDL_RenderLine(renderer,x,y-3,x+8,y-3);
        if (style & 4)
            SDL_RenderLine(renderer, x, y + 12, x + 8, y + 12);
        x += 8;
    }
    return true;
}
/* Prepare display text for the font styled. */
static bool cd_font_styled_text(CdFont *font, SDL_Renderer *renderer,float x,float y,const char *text,int style) {
    return cd_font_markup_text(font,renderer,x,y,text,style,false);
}
/* Prepare display text for the font. */
static bool cd_font_text(CdFont *font, SDL_Renderer *renderer, float x, float y, const char *text) {
    return cd_font_styled_text(font, renderer, x, y, text, 0);
}
#endif
