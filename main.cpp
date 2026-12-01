// GLEW must be included before any header that includes the platform OpenGL header.
#include <GL/glew.h>

#include <SFML/Window.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef GREEN_TRIANGLE_SHADER_DIR
#define GREEN_TRIANGLE_SHADER_DIR "shaders"
#endif

namespace
{
    const char* GlErrorName(GLenum error)
    {
        switch (error)
        {
        case GL_INVALID_ENUM:
            return "GL_INVALID_ENUM";
        case GL_INVALID_VALUE:
            return "GL_INVALID_VALUE";
        case GL_INVALID_OPERATION:
            return "GL_INVALID_OPERATION";
        case GL_OUT_OF_MEMORY:
            return "GL_OUT_OF_MEMORY";
        case GL_INVALID_FRAMEBUFFER_OPERATION:
            return "GL_INVALID_FRAMEBUFFER_OPERATION";
        default:
            return "Unknown OpenGL error";
        }
    }

    // glGetError returns and clears one pending error. Read until the queue is empty
    // so that one failure does not hide another one.
    void CheckGlError(const char* operation)
    {
        std::vector<GLenum> errors;

        for (GLenum error = glGetError(); error != GL_NO_ERROR; error =
             glGetError())
        {
            errors.push_back(error);
        }

        if (!errors.empty())
        {
            std::ostringstream message;
            message << "OpenGL error after " << operation << ":";

            for (const GLenum error : errors)
            {
                message << "\n  " << GlErrorName(error) << " (0x" << std::hex <<
                    error << ")";
            }

            throw std::runtime_error(message.str());
        }
    }

#define GL_CHECK(expression)       \
    do                             \
    {                              \
        expression;                \
        CheckGlError(#expression); \
    } while (false)

    std::string ReadTextFile(const std::filesystem::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            throw std::runtime_error(
                "Cannot open shader file: " + path.string());
        }

        std::ostringstream contents;
        contents << file.rdbuf();
        return contents.str();
    }

    std::string GetShaderInfoLog(GLuint shader)
    {
        GLint logLength = 0;
        GL_CHECK(glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength));

        if (logLength <= 1)
        {
            return {};
        }

        std::vector<GLchar> log(static_cast<std::size_t>(logLength), '\0');
        GLsizei written = 0;
        GL_CHECK(glGetShaderInfoLog(shader, logLength, &written, log.data()));

        return std::string(log.data(),
                           static_cast<std::size_t>(std::max<GLsizei>(
                               written, 0)));
    }

    std::string GetProgramInfoLog(GLuint program)
    {
        GLint logLength = 0;
        GL_CHECK(glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength));

        if (logLength <= 1)
        {
            return {};
        }

        std::vector<GLchar> log(static_cast<std::size_t>(logLength), '\0');
        GLsizei written = 0;
        GL_CHECK(glGetProgramInfoLog(program, logLength, &written, log.data()));

        return std::string(log.data(),
                           static_cast<std::size_t>(std::max<GLsizei>(
                               written, 0)));
    }

    GLuint CompileShader(GLenum shaderType, const std::string& source,
                         const char* shaderName)
    {
        GLuint shader = glCreateShader(shaderType);
        CheckGlError("glCreateShader");

        if (shader == 0)
        {
            throw std::runtime_error(
                std::string("glCreateShader failed for ") + shaderName);
        }

        const GLchar* sourcePointer = source.c_str();
        const GLint sourceLength = static_cast<GLint>(source.size());
        GL_CHECK(glShaderSource(shader, 1, &sourcePointer, &sourceLength));
        GL_CHECK(glCompileShader(shader));

        GLint compiled = GL_FALSE;
        GL_CHECK(glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled));

        if (compiled != GL_TRUE)
        {
            const std::string log = GetShaderInfoLog(shader);
            GL_CHECK(glDeleteShader(shader));
            throw std::runtime_error(
                std::string("Shader compilation failed (") + shaderName + "):\n"
                + log);
        }

        std::cout << shaderName << " shader compiled successfully.\n";
        return shader;
    }

    GLuint CreateShaderProgram(const std::filesystem::path& vertexPath,
                               const std::filesystem::path& fragmentPath)
    {
        const std::string vertexSource = ReadTextFile(vertexPath);
        const std::string fragmentSource = ReadTextFile(fragmentPath);

        GLuint vertexShader = CompileShader(GL_VERTEX_SHADER, vertexSource,
                                            "Vertex");
        GLuint fragmentShader = 0;
        GLuint program = 0;

        try
        {
            fragmentShader = CompileShader(GL_FRAGMENT_SHADER, fragmentSource,
                                           "Fragment");

            program = glCreateProgram();
            CheckGlError("glCreateProgram");
            if (program == 0)
            {
                throw std::runtime_error("glCreateProgram returned 0.");
            }

            GL_CHECK(glAttachShader(program, vertexShader));
            GL_CHECK(glAttachShader(program, fragmentShader));
            GL_CHECK(glLinkProgram(program));

            GLint linked = GL_FALSE;
            GL_CHECK(glGetProgramiv(program, GL_LINK_STATUS, &linked));

            if (linked != GL_TRUE)
            {
                throw std::runtime_error(
                    "Shader program linking failed:\n" + GetProgramInfoLog(
                        program));
            }

            GL_CHECK(glDetachShader(program, vertexShader));
            GL_CHECK(glDetachShader(program, fragmentShader));
            GL_CHECK(glDeleteShader(vertexShader));
            vertexShader = 0;
            GL_CHECK(glDeleteShader(fragmentShader));
            fragmentShader = 0;

            std::cout << "Shader program linked successfully.\n";
            return program;
        }
        catch (...)
        {
            // Best-effort cleanup; keep the original exception as the useful error.
            if (program != 0)
            {
                glDeleteProgram(program);
            }
            if (vertexShader != 0)
            {
                glDeleteShader(vertexShader);
            }
            if (fragmentShader != 0)
            {
                glDeleteShader(fragmentShader);
            }
            throw;
        }
    }

    struct GlResources
    {
        GLuint program = 0;
        GLuint vertexArray = 0;
        GLuint vertexBuffer = 0;

        void Release()
        {
            if (vertexBuffer != 0)
            {
                const GLuint handle = vertexBuffer;
                vertexBuffer = 0;
                GL_CHECK(glDeleteBuffers(1, &handle));
            }
            if (vertexArray != 0)
            {
                const GLuint handle = vertexArray;
                vertexArray = 0;
                GL_CHECK(glDeleteVertexArrays(1, &handle));
            }
            if (program != 0)
            {
                const GLuint handle = program;
                program = 0;
                GL_CHECK(glDeleteProgram(handle));
            }
        }

        ~GlResources()
        {
            // This object is created after the SFML window, so its destructor runs
            // while the window's OpenGL context is still alive. This fallback also
            // runs if an exception interrupts initialization or rendering.
            if (vertexBuffer != 0)
            {
                glDeleteBuffers(1, &vertexBuffer);
            }
            if (vertexArray != 0)
            {
                glDeleteVertexArrays(1, &vertexArray);
            }
            if (program != 0)
            {
                glDeleteProgram(program);
            }
        }
    };
} // namespace

int main()
{
    try
    {
        constexpr unsigned int windowWidth = 800;
        constexpr unsigned int windowHeight = 600;

        // Request a modern OpenGL context. The assignment's shaders use GLSL 330.
        sf::ContextSettings contextSettings;
        contextSettings.majorVersion = 3;
        contextSettings.minorVersion = 3;
        contextSettings.attributeFlags = sf::ContextSettings::Core;

        sf::Window window(sf::VideoMode({windowWidth, windowHeight}),
                          "Green Triangle - OpenGL + SFML",
                          sf::Style::Default,
                          sf::State::Windowed,
                          contextSettings);

        if (!window.isOpen())
        {
            throw std::runtime_error("SFML could not create the window.");
        }
        if (!window.setActive(true))
        {
            throw std::runtime_error("Could not activate the OpenGL context.");
        }
        window.setVerticalSyncEnabled(true);

        // Load modern OpenGL entry points only after a context has been created
        // and made current.
        glewExperimental = GL_TRUE;
        const GLenum glewStatus = glewInit();
        if (glewStatus != GLEW_OK)
        {
            const auto* reason = glewGetErrorString(glewStatus);
            throw std::runtime_error("GLEW initialization failed: " +
                std::string(reinterpret_cast<const char*>(reason)));
        }

        // Some GLEW builds probe extensions in a way that leaves GL_INVALID_ENUM
        // in a core context. Clear only GLEW's startup error before our own checks.
        bool clearedGlewStartupError = false;
        while (glGetError() != GL_NO_ERROR)
        {
            clearedGlewStartupError = true;
        }
        if (clearedGlewStartupError)
        {
            std::cerr <<
                "Note: cleared an OpenGL startup error left by GLEW initialization.\n";
        }

        const sf::ContextSettings actualSettings = window.getSettings();
        if (actualSettings.majorVersion < 3 ||
            (actualSettings.majorVersion == 3 && actualSettings.minorVersion <
                3))
        {
            throw std::runtime_error(
                "The created context is older than OpenGL 3.3.");
        }
        if (GLEW_VERSION_3_3 == GL_FALSE)
        {
            throw std::runtime_error(
                "The OpenGL driver does not expose OpenGL 3.3.");
        }

        const auto* version = glGetString(GL_VERSION);
        CheckGlError("glGetString(GL_VERSION)");
        std::cout << "OpenGL context: "
            << (version != nullptr
                    ? reinterpret_cast<const char*>(version)
                    : "unknown")
            << "\n";

        GL_CHECK(
            glViewport(0, 0, static_cast<GLsizei>(windowWidth), static_cast<
                GLsizei>(windowHeight)));
        GL_CHECK(glClearColor(0.0F, 0.0F, 0.0F, 1.0F));

        GlResources resources;
        const std::filesystem::path shaderDirectory = GREEN_TRIANGLE_SHADER_DIR;
        resources.program = CreateShaderProgram(
            shaderDirectory / "triangle.vert",
            shaderDirectory / "triangle.frag");

        // The attribute is intentionally queried by name to match the lab task.
        const GLint positionLocation = glGetAttribLocation(
            resources.program, "aPosition");
        CheckGlError("glGetAttribLocation(aPosition)");
        if (positionLocation == -1)
        {
            throw std::runtime_error(
                "Attribute 'aPosition' was not found in the linked shader program.");
        }

        // Three vertices in normalized device coordinates: bottom-left,
        // bottom-right, and top-center. The triangle is centered in the window.
        constexpr std::array<GLfloat, 6> vertices = {
            -0.60F, -0.50F,
            0.60F, -0.50F,
            0.00F, 0.60F
        };

        // A VAO is required by the OpenGL 3.3 Core Profile. It remembers the
        // VBO-to-attribute connection configured below.
        GL_CHECK(glGenVertexArrays(1, &resources.vertexArray));
        if (resources.vertexArray == 0)
        {
            throw std::runtime_error("glGenVertexArrays did not create a VAO.");
        }

        GL_CHECK(glGenBuffers(1, &resources.vertexBuffer));
        if (resources.vertexBuffer == 0)
        {
            throw std::runtime_error("glGenBuffers did not create a VBO.");
        }

        GL_CHECK(glBindVertexArray(resources.vertexArray));
        GL_CHECK(glBindBuffer(GL_ARRAY_BUFFER, resources.vertexBuffer));
        GL_CHECK(glBufferData(GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(sizeof(vertices)),
            vertices.data(),
            GL_STATIC_DRAW));
        GL_CHECK(glVertexAttribPointer(static_cast<GLuint>(positionLocation),
            2,
            GL_FLOAT,
            GL_FALSE,
            static_cast<GLsizei>(2 * sizeof(GLfloat)),
            nullptr));
        GL_CHECK(
            glEnableVertexAttribArray(static_cast<GLuint>(positionLocation)));

        // Unbind the buffer and VAO after configuration. The VAO keeps the
        // attribute's VBO association, so it remains valid for drawing.
        GL_CHECK(glBindBuffer(GL_ARRAY_BUFFER, 0));
        GL_CHECK(glBindVertexArray(0));

        std::cout << "VBO and VAO initialized. Close the window to exit.\n";

        bool running = true;
        while (running)
        {
            while (const std::optional event = window.pollEvent())
            {
                if (event->is<sf::Event::Closed>())
                {
                    running = false;
                }
                else if (const auto* resized = event->getIf<
                    sf::Event::Resized>())
                {
                    GL_CHECK(glViewport(0,
                        0,
                        static_cast<GLsizei>(resized->size.x),
                        static_cast<GLsizei>(resized->size.y)));
                }
            }

            if (!running)
            {
                break;
            }

            GL_CHECK(glClear(GL_COLOR_BUFFER_BIT));
            GL_CHECK(glUseProgram(resources.program));
            GL_CHECK(glBindVertexArray(resources.vertexArray));
            GL_CHECK(glDrawArrays(GL_TRIANGLES, 0, 3));
            GL_CHECK(glBindVertexArray(0));
            GL_CHECK(glUseProgram(0));

            window.display();
        }

        resources.Release();
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    }
}
