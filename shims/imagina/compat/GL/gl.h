/*
  Imagina keeps its image in an OpenGL texture. We never display it, so these
  functions do nothing.
*/
#pragma once

#include "../windows_compat.h"

using GLuint = unsigned;
using GLint = int;
using GLenum = unsigned;
using GLsizei = int;

enum {
  GL_CLAMP_TO_EDGE,
  GL_FLOAT,
  GL_LINEAR,
  GL_NEAREST,
  GL_R32F,
  GL_RED,
  GL_TEXTURE_2D,
  GL_TEXTURE_MAG_FILTER,
  GL_TEXTURE_MIN_FILTER,
  GL_TEXTURE_WRAP_S,
  GL_TEXTURE_WRAP_T
};

inline void glGenTextures(GLsizei, GLuint *) {}
inline void glDeleteTextures(GLsizei, const GLuint *) {}
inline void glBindTexture(GLenum, GLuint) {}
inline void glTexParameteri(GLenum, GLenum, GLint) {}
inline void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum,
                         GLenum, const void *) {}
inline void glTexSubImage2D(GLenum, GLint, GLint, GLint, GLsizei, GLsizei,
                            GLenum, GLenum, const void *) {}
