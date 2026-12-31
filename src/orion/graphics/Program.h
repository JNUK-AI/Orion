#pragma once
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#include <glm/gtc/type_ptr.hpp>
#include <initializer_list>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

namespace orion::graphics {
/// @brief Compile one OpenGL shader stage.
/// @details Deletes a failed shader and throws std::runtime_error containing the compiler log.
/// @param type OpenGL stage enumeration.
/// @param source Null-terminated GLSL source.
/// @return Compiled shader handle whose deletion belongs to the caller.
inline GLuint compile(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!static_cast<bool>(ok)) {
        char log[4096] { };
        glGetShaderInfoLog(shader, static_cast<int>(sizeof(log)), nullptr, log);
        glDeleteShader(shader);
        throw std::runtime_error(log);
    }
    return shader;
}

/// @brief Own a linked program and its uniform cache.
/// @details The creating context must remain current while using or destroying the program.
class Program {
public:
    /// @brief Link vertex and fragment stages.
    /// @details Releases intermediate handles on failure and reports shader diagnostics through
    /// std::runtime_error.
    /// @param vertex Null-terminated vertex shader source.
    /// @param fragment Null-terminated fragment shader source.
    Program(const char* vertex, const char* fragment)
        : Program({ { GL_VERTEX_SHADER, vertex }, { GL_FRAGMENT_SHADER, fragment } })
    {
    }

    /// @brief Link an explicit set of stages.
    /// @details Delete shaders after linking even on an error.
    /// @param stages Pairs of shader type and source text.
    explicit Program(std::initializer_list<std::pair<GLenum, const char*>> stages)
    {
        GLuint program = glCreateProgram();
        try {
            for (auto [type, source] : stages) {
                GLuint stage = compile(static_cast<unsigned int>(type), source);
                glAttachShader(program, stage);
                glDeleteShader(stage);
            }
            glLinkProgram(program);
            GLint ok = 0;
            glGetProgramiv(program, GL_LINK_STATUS, &ok);
            if (!static_cast<bool>(ok)) {
                char log[4096] { };
                glGetProgramInfoLog(program, static_cast<int>(sizeof(log)), nullptr, log);
                throw std::runtime_error(log);
            }
            m_name = program;
        } catch (...) {
            glDeleteProgram(program);
            throw;
        }
    }

    /// @brief Release the linked program.
    /// @details Deletes the OpenGL name on the current context.
    ~Program()
    {
        glDeleteProgram(m_name);
    }

    /// @brief Disallow program copying.
    /// @details One wrapper owns the linked program name.
    /// @param other Source that would share the handle.
    Program(const Program& other) = delete;

    /// @brief Disallow program copy assignment.
    /// @details Copying would duplicate ownership of the GL name.
    /// @param other Proposed source program.
    /// @return No result is available because assignment is deleted.
    Program& operator=(const Program& other) = delete;

    /// @brief Disable move construction.
    /// @details The linked program belongs to one OpenGL context.
    /// @param other Source object.
    Program(Program&& other) = delete;
    /// @brief Disable move assignment.
    /// @details The linked program belongs to one OpenGL context.
    /// @param other Source object.
    /// @return No result because assignment is deleted.
    Program& operator=(Program&& other) = delete;

    /// @brief Activate the linked program.
    /// @details Subsequent uniform updates and draws use this program until another is bound.
    void use() const
    {
        glUseProgram(m_name);
    }

    /// @brief Look up a uniform location.
    /// @details Queries the driver once per name and caches inactive locations as well.
    /// @param key Uniform name in the linked shaders.
    /// @return Uniform location or negative one for an inactive name.
    GLint location(const std::string& key)
    {
        auto [it, added] = m_locations.try_emplace(key);
        if (added)
            it->second = glGetUniformLocation(m_name, key.c_str());
        return it->second;
    }

    /// @brief Upload a matrix uniform.
    /// @details The current program receives one column-major matrix without transposition.
    /// @param key Shader uniform name.
    /// @param matrix Matrix to upload.
    void set(const std::string& key, const glm::mat4& matrix)
    {
        glUniformMatrix4fv(location(key), 1, GL_FALSE, glm::value_ptr(matrix));
    }

    /// @brief Upload a vector uniform.
    /// @details Writes the three components to the currently bound program.
    /// @param key Shader uniform name.
    /// @param value Vector to upload.
    void set(const std::string& key, glm::vec3 value)
    {
        glUniform3fv(location(key), 1, glm::value_ptr(value));
    }

private:
    GLuint m_name; ///< Owned linked program name.
    std::map<std::string, GLint> m_locations; ///< Cached locations including inactive uniforms.
};

}
