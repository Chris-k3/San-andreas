// reSA Android Evolved: los pases de los mods de graficos, en el hilo de OpenGL (la cola de render, rqResaPostFx).
//
// Cada pase es un shader de fragmentos del mod dibujado a pantalla completa sobre una copia de la imagen. Al shader se
// le antepone una cabecera con la precision, v_uv y los uniformes que da el juego (ResaGraficosCabecera, para el
// LEEME de los mods). Un shader que no compila se avisa en el log una vez y ese pase deja de dibujarse.
#include <GLES2/gl2.h>
#include <stdio.h>
#include <string.h>

#include <map>
#include <string>

#include "../../../upstream/sa_modern/port/linux/renderer/glue/resa_fx.h"

// graficos.cpp: el codigo del shader de un pase (NULL si no hay), y su nombre para el log
const char *ResaGraficosShader(int pase, const char **nombre);

namespace {

const char VERTICES[] = "attribute vec2 a_posicion;\n"
                        "varying vec2 v_uv;\n"
                        "void main()\n"
                        "{\n"
                        "    v_uv = a_posicion * 0.5 + 0.5;\n"
                        "    gl_Position = vec4(a_posicion, 0.0, 1.0);\n"
                        "}\n";

const char CABECERA[] = "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
                        "precision highp float;\n"
                        "#else\n"
                        "precision mediump float;\n"
                        "#endif\n"
                        "varying vec2 v_uv;\n"
                        "uniform sampler2D u_escena;\n"
                        "uniform vec2 u_texel;\n"
                        "uniform vec2 u_resolucion;\n"
                        "uniform vec4 u_color1;\n"
                        "uniform vec4 u_color2;\n"
                        "uniform vec4 u_clima;\n"
                        "uniform float u_tiempo;\n"
                        "uniform vec4 u_param;\n"
                        "uniform vec4 u_param2;\n"
                        "#line 1\n";

struct Programa
{
    GLuint id;
    GLint texel, resolucion, color1, color2, clima, tiempo, param, param2;
    bool fallo;
};

std::map<int, Programa> programas;
GLuint cuadro, textura;
int texAncho, texAlto;

GLuint Compilar(GLenum tipo, const char *const *partes, int n, const char *nombre)
{
    GLuint s = glCreateShader(tipo);
    glShaderSource(s, n, partes, NULL);
    glCompileShader(s);
    GLint bien = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &bien);
    if (!bien) {
        char log[1024] = "";
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        fprintf(stderr, "graficos: el shader de %s no compila: %s\n", nombre, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

Programa *ElPrograma(int pase)
{
    std::map<int, Programa>::iterator i = programas.find(pase);
    if (i != programas.end())
        return i->second.fallo ? NULL : &i->second;
    Programa &p = programas[pase];
    memset(&p, 0, sizeof(p));
    p.fallo = true;
    const char *nombre = "?";
    const char *codigo = ResaGraficosShader(pase, &nombre);
    if (!codigo)
        return NULL;
    const char *v[] = {VERTICES};
    const char *f[] = {CABECERA, codigo};
    GLuint vs = Compilar(GL_VERTEX_SHADER, v, 1, nombre);
    GLuint fs = vs ? Compilar(GL_FRAGMENT_SHADER, f, 2, nombre) : 0;
    if (!fs) {
        if (vs)
            glDeleteShader(vs);
        return NULL;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glBindAttribLocation(prog, 0, "a_posicion");
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint bien = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &bien);
    if (!bien) {
        char log[1024] = "";
        glGetProgramInfoLog(prog, sizeof(log), NULL, log);
        fprintf(stderr, "graficos: el shader de %s no enlaza: %s\n", nombre, log);
        glDeleteProgram(prog);
        return NULL;
    }
    p.id = prog;
    p.texel = glGetUniformLocation(prog, "u_texel");
    p.resolucion = glGetUniformLocation(prog, "u_resolucion");
    p.color1 = glGetUniformLocation(prog, "u_color1");
    p.color2 = glGetUniformLocation(prog, "u_color2");
    p.clima = glGetUniformLocation(prog, "u_clima");
    p.tiempo = glGetUniformLocation(prog, "u_tiempo");
    p.param = glGetUniformLocation(prog, "u_param");
    p.param2 = glGetUniformLocation(prog, "u_param2");
    GLint antes;
    glGetIntegerv(GL_CURRENT_PROGRAM, &antes);
    glUseProgram(prog);
    glUniform1i(glGetUniformLocation(prog, "u_escena"), 0);
    glUseProgram(antes);
    p.fallo = false;
    fprintf(stderr, "graficos: shader de %s listo\n", nombre);
    return &p;
}

}  // namespace

extern "C" unsigned resa_fx_textura(int ancho, int alto)
{
    GLint activa, antes;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activa);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &antes);
    if (!textura)
        glGenTextures(1, &textura);
    if (ancho != texAncho || alto != texAlto) {
        glBindTexture(GL_TEXTURE_2D, textura);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ancho, alto, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        texAncho = ancho;
        texAlto = alto;
    }
    glBindTexture(GL_TEXTURE_2D, antes);
    glActiveTexture(activa);
    return textura;
}

extern "C" void resa_fx_dibujar(const ResaFxDatos *d, unsigned tex)
{
    Programa *p = ElPrograma(d->pase);
    if (!p)
        return;

    // lo que el pase cambia, para dejarlo como estaba (la cola de render guarda su estado y no lo vuelve a poner)
    GLint programa, activa, tex0, buffer, vista[4];
    GLint attrActivo, attrTam, attrTipo, attrNorm, attrPaso, attrBuffer;
    GLvoid *attrPuntero;
    GLboolean mezcla, profundidad, caras, tijera, plantilla, escribeProf, mascara[4];
    glGetIntegerv(GL_CURRENT_PROGRAM, &programa);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activa);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
    glGetIntegerv(GL_VIEWPORT, vista);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &attrActivo);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_SIZE, &attrTam);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_TYPE, &attrTipo);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &attrNorm);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &attrPaso);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &attrBuffer);
    glGetVertexAttribPointerv(0, GL_VERTEX_ATTRIB_ARRAY_POINTER, &attrPuntero);
    mezcla = glIsEnabled(GL_BLEND);
    profundidad = glIsEnabled(GL_DEPTH_TEST);
    caras = glIsEnabled(GL_CULL_FACE);
    tijera = glIsEnabled(GL_SCISSOR_TEST);
    plantilla = glIsEnabled(GL_STENCIL_TEST);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &escribeProf);
    glGetBooleanv(GL_COLOR_WRITEMASK, mascara);

    if (!cuadro) {
        static const GLfloat q[] = {-1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f};
        glGenBuffers(1, &cuadro);
        glBindBuffer(GL_ARRAY_BUFFER, cuadro);
        glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STATIC_DRAW);
    }

    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDepthMask(GL_FALSE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, d->ancho, d->alto);
    glUseProgram(p->id);
    glBindTexture(GL_TEXTURE_2D, tex);
    if (p->texel >= 0)
        glUniform2f(p->texel, 1.0f / d->ancho, 1.0f / d->alto);
    if (p->resolucion >= 0)
        glUniform2f(p->resolucion, (float)d->ancho, (float)d->alto);
    if (p->color1 >= 0)
        glUniform4fv(p->color1, 1, d->color1);
    if (p->color2 >= 0)
        glUniform4fv(p->color2, 1, d->color2);
    if (p->clima >= 0)
        glUniform4fv(p->clima, 1, d->clima);
    if (p->tiempo >= 0)
        glUniform1f(p->tiempo, d->tiempo);
    if (p->param >= 0)
        glUniform4fv(p->param, 1, d->param);
    if (p->param2 >= 0)
        glUniform4fv(p->param2, 1, d->param + 4);
    glBindBuffer(GL_ARRAY_BUFFER, cuadro);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    // de vuelta
    glBindBuffer(GL_ARRAY_BUFFER, attrBuffer);
    glVertexAttribPointer(0, attrTam, attrTipo, attrNorm, attrPaso, attrPuntero);
    if (!attrActivo)
        glDisableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBindTexture(GL_TEXTURE_2D, tex0);
    glActiveTexture(activa);
    glUseProgram(programa);
    glViewport(vista[0], vista[1], vista[2], vista[3]);
    glColorMask(mascara[0], mascara[1], mascara[2], mascara[3]);
    glDepthMask(escribeProf);
    if (mezcla)
        glEnable(GL_BLEND);
    if (profundidad)
        glEnable(GL_DEPTH_TEST);
    if (caras)
        glEnable(GL_CULL_FACE);
    if (tijera)
        glEnable(GL_SCISSOR_TEST);
    if (plantilla)
        glEnable(GL_STENCIL_TEST);
}
