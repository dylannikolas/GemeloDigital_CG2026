#include "Shader.h"
#include <glm/gtc/type_ptr.hpp>
#include <iostream>

bool Shader::compileFromSource(const char* vertexSrc, const char* fragmentSrc) {
    auto compile = [](GLenum type, const char* src) -> unsigned int {
        unsigned int s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        int ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024];
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "[Shader Error] " << log << std::endl;
        }
        return s;
    };

    unsigned int vs = compile(GL_VERTEX_SHADER, vertexSrc);
    unsigned int fs = compile(GL_FRAGMENT_SHADER, fragmentSrc);
    ID = glCreateProgram();
    glAttachShader(ID, vs);
    glAttachShader(ID, fs);
    glLinkProgram(ID);

    int ok = 0;
    glGetProgramiv(ID, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(ID, sizeof(log), nullptr, log);
        std::cerr << "[Program Link Error] " << log << std::endl;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return ok == GL_TRUE;
}

void Shader::use() const { glUseProgram(ID); }
void Shader::setBool(const std::string& n, bool v) const { glUniform1i(glGetUniformLocation(ID, n.c_str()), (int)v); }
void Shader::setInt(const std::string& n, int v) const { glUniform1i(glGetUniformLocation(ID, n.c_str()), v); }
void Shader::setFloat(const std::string& n, float v) const { glUniform1f(glGetUniformLocation(ID, n.c_str()), v); }
void Shader::setVec2(const std::string& n, const glm::vec2& v) const { glUniform2fv(glGetUniformLocation(ID, n.c_str()), 1, glm::value_ptr(v)); }
void Shader::setVec3(const std::string& n, const glm::vec3& v) const { glUniform3fv(glGetUniformLocation(ID, n.c_str()), 1, glm::value_ptr(v)); }
void Shader::setMat4(const std::string& n, const glm::mat4& m) const { glUniformMatrix4fv(glGetUniformLocation(ID, n.c_str()), 1, GL_FALSE, glm::value_ptr(m)); }
void Shader::setMat4Array(const std::string& n, const glm::mat4* mats, int count) const {
    glUniformMatrix4fv(glGetUniformLocation(ID, n.c_str()), count, GL_FALSE, glm::value_ptr(mats[0]));
}
