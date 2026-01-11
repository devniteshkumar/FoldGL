#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <string>
#include <sstream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "renderer/shader.hpp"
#include "renderer/mesh.hpp"
#include "renderer/camera.hpp"
#include "renderer/protein_visualizer.hpp"
#include "pdb/model.hpp"
#include <vector>
#include <iostream>
#include "utils/fileio.hpp"
#include "physics/unfold.hpp"
#include "utils/stb_image.h"

// Mouse state
float lastX = 400.0f;
float lastY = 300.0f;
bool firstMouse = true;
Camera *g_camera = nullptr;
void mouse_callback(GLFWwindow *window, double xpos, double ypos)
{
    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }
    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;
    if (g_camera)
        g_camera->ProcessMouseMovement(xoffset, yoffset);
}

// Helper functions for model to mesh conversion
std::vector<glm::vec3> getCAPositions(const pdb::Model &model)
{
    std::vector<glm::vec3> ca_positions;
    for (const auto &chain : model.chains)
    {
        for (const auto &res : chain->residues)
        {
            for (const auto &atom : res->atoms)
            {
                if (atom->name == "CA")
                {
                    ca_positions.push_back(glm::vec3(atom->x, atom->y, atom->z));
                }
            }
        }
    }
    return ca_positions;
}

std::vector<Vertex> generateTubeVertices(const std::vector<glm::vec3> &ca_positions, int segments, float radius, float maxDistance)
{
    std::vector<Vertex> vertices;
    for (size_t i = 0; i < ca_positions.size(); ++i)
    {
        glm::vec3 p = ca_positions[i];
        glm::vec3 dir;
        if (i == 0)
            dir = glm::normalize(ca_positions[i + 1] - p);
        else if (i == ca_positions.size() - 1)
            dir = glm::normalize(p - ca_positions[i - 1]);
        else
            dir = glm::normalize(ca_positions[i + 1] - ca_positions[i - 1]);

        glm::vec3 up = glm::vec3(0, 1, 0);
        if (fabs(glm::dot(dir, up)) > 0.99f)
            up = glm::vec3(1, 0, 0);
        glm::vec3 right = glm::normalize(glm::cross(dir, up));
        glm::vec3 normal = glm::normalize(glm::cross(right, dir));

        for (int j = 0; j < segments; ++j)
        {
            float theta = 2.0f * 3.1415926f * float(j) / float(segments);
            glm::vec3 circ = (right * cosf(theta) * radius) + (normal * sinf(theta) * radius);
            Vertex v;
            v.Position = p + circ;
            v.Normal = glm::normalize(circ);
            vertices.push_back(v);
        }
    }
    return vertices;
}

std::vector<std::vector<unsigned int>> generateTubeIndices(const std::vector<glm::vec3> &ca_positions, int segments, float maxDistance)
{
    std::vector<std::vector<unsigned int>> indices(1);
    int k = 0;
    for (size_t i = 1; i < ca_positions.size(); ++i)
    {
        float dist = glm::distance(ca_positions[i], ca_positions[i - 1]);
        if (dist > maxDistance)
        {
            indices.push_back(std::vector<unsigned int>());
            k++;
            continue;
        }
        for (int j = 0; j < segments; ++j)
        {
            int curr = (i - 1) * segments + j;
            int next = i * segments + j;
            int curr_next = (i - 1) * segments + (j + 1) % segments;
            int next_next = i * segments + (j + 1) % segments;

            indices[k].push_back(curr);
            indices[k].push_back(next);
            indices[k].push_back(curr_next);

            indices[k].push_back(curr_next);
            indices[k].push_back(next);
            indices[k].push_back(next_next);
        }
    }
    return indices;
}

std::vector<Mesh> modelToMesh(const pdb::Model &model)
{
    std::vector<glm::vec3> ca_positions = getCAPositions(model);
    std::vector<Vertex> vertices = generateTubeVertices(ca_positions, 12, 1.0f, 4.5f);
    std::vector<std::vector<unsigned int>> indices = generateTubeIndices(ca_positions, 12, 4.5f);

    std::vector<Mesh> meshes;
    meshes.reserve(indices.size());
    for (size_t i = 0; i < indices.size(); ++i)
    {
        if (indices[i].empty())
            continue;                              // skip empty groups
        meshes.emplace_back(vertices, indices[i]); // construct in-place (no extra copy)
    }

    return meshes;
}

void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    glViewport(0, 0, width, height);
}

// Window / UI state
bool mouseCaptured = false;
bool isFullscreen = false;
int wined_x = 100, wined_y = 100, wined_w = 1280, wined_h = 800;
bool fullscreenKeyPrev = false;
bool captureKeyPrev = false;
bool helpKeyPrev = false;

// FPS title state
int frameCount = 0;
double fpsLastTime = 0.0;

// Unfolding control flag
bool unfoldingActive = false;
bool unfoldKeyPrev = false;

// Visualization mode state
VisualizationMode currentMode = VisualizationMode::CARTOON;
bool mode1KeyPrev = false;
bool mode2KeyPrev = false;
bool mode3KeyPrev = false;
bool mode4KeyPrev = false;
bool mode5KeyPrev = false;
bool modeChanged = true; // Flag to trigger mesh regeneration

void processInput(GLFWwindow *window, Camera &camera, float deltaTime)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard('W', deltaTime);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard('S', deltaTime);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard('A', deltaTime);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard('D', deltaTime);
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
        camera.ProcessKeyboard('Q', deltaTime);
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
        camera.ProcessKeyboard('E', deltaTime);

    // Toggle unfolding on 'U' key press (not hold)
    bool unfoldKey = glfwGetKey(window, GLFW_KEY_U) == GLFW_PRESS;
    if (unfoldKey && !unfoldKeyPrev) {
        unfoldingActive = !unfoldingActive;
    }
    unfoldKeyPrev = unfoldKey;
    
    // Visualization mode switching
    bool mode1Key = glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS;
    if (mode1Key && !mode1KeyPrev) {
        currentMode = VisualizationMode::CARTOON;
        modeChanged = true;
    }
    mode1KeyPrev = mode1Key;
    
    bool mode2Key = glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS;
    if (mode2Key && !mode2KeyPrev) {
        currentMode = VisualizationMode::BALL_AND_STICK;
        modeChanged = true;
    }
    mode2KeyPrev = mode2Key;
    
    bool mode3Key = glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS;
    if (mode3Key && !mode3KeyPrev) {
        currentMode = VisualizationMode::SPACE_FILLING;
        modeChanged = true;
    }
    mode3KeyPrev = mode3Key;
    
    bool mode4Key = glfwGetKey(window, GLFW_KEY_4) == GLFW_PRESS;
    if (mode4Key && !mode4KeyPrev) {
        currentMode = VisualizationMode::BACKBONE;
        modeChanged = true;
    }
    mode4KeyPrev = mode4Key;
    
    bool mode5Key = glfwGetKey(window, GLFW_KEY_5) == GLFW_PRESS;
    if (mode5Key && !mode5KeyPrev) {
        currentMode = VisualizationMode::WIREFRAME;
        modeChanged = true;
    }
    mode5KeyPrev = mode5Key;
}

void setShaderUniforms(Shader &shader, Camera &camera, glm::vec3 lightPos)
{
    // glm::mat4 model = glm::rotate(glm::mat4(1.0f), (float)glfwGetTime(), glm::vec3(0.5f, 1.0f, 0.0f));
    glm::mat4 model = glm::mat4(1.0f);
    glm::mat4 view = camera.GetViewMatrix();
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 1000.0f);

    shader.setMat4("model", model);
    shader.setMat4("view", view);
    shader.setMat4("projection", projection);
    // Set lightPos to camera position
    shader.setVec3("lightPos", camera.GetPosition());
    shader.setVec3("viewPos", camera.GetPosition());
    shader.setVec3("lightColor", glm::vec3(1.0f, 1.0f, 1.0f));
    // shader.setVec3("objectColor", glm::vec3(0.2f, 0.6f, 1.0f));
}

int main(int argc, char **argv)
{
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    // Enable MSAA and make the window resizable by default
    glfwWindowHint(GLFW_SAMPLES, 4);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    // Default windowed size (centered on primary monitor)
    const GLFWvidmode *mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
    int winW = wined_w;
    int winH = wined_h;
    GLFWwindow *window = glfwCreateWindow(winW, winH, "FoldGL - 3D Mesh Renderer", NULL, NULL);
    if (!window)
    {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    // Center the window on primary monitor
    int monX, monY;
    glfwGetMonitorPos(glfwGetPrimaryMonitor(), &monX, &monY);
    int monW = mode->width;
    int monH = mode->height;
    int posX = monX + (monW - winW) / 2;
    int posY = monY + (monH - winH) / 2;
    glfwSetWindowPos(window, posX, posY);

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    // Default: do not capture mouse immediately (toggle with 'G')
    mouseCaptured = false;
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    // Enable MSAA
    glEnable(GL_MULTISAMPLE);

    glEnable(GL_DEPTH_TEST);

    Shader meshShader(fileio_getpath("shader/mesh.vert", 1), fileio_getpath("shader/mesh.frag", 1));

    // Load PDB
    if (argc < 2)
    {
        std::cerr << "Usage: " << argv[0] << " <pdb_file>\n";
        return 1;
    }

    std::ifstream pdbFile(argv[1]);
    if (!pdbFile)
    {
        std::cerr << "Error: could not open file " << argv[1] << "\n";
        return 1;
    }
    pdb::Reader reader(pdbFile);
    auto model = reader.read();
    if (!model)
    {
        std::cerr << "Error: failed to read PDB file" << std::endl;
        return 1;
    }
    std::cout << "Atoms: " << model->atoms.size() << " Connections: " << model->connections.size() << std::endl;

    // Build unfolding simulation on CA trace
    UnfoldSim sim(*model);

    // Initial mesh from CA positions using ProteinVisualizer
    std::vector<glm::vec3> ca_positions = getCAPositions(*model);
    std::vector<Mesh> cube = ProteinVisualizer::generateMeshes(*model, currentMode, ca_positions);

    // Assign a distinct color to each mesh
    std::vector<glm::vec3> meshColors;
    meshColors.reserve(cube.size());
    for (size_t i = 0; i < cube.size(); ++i)
    {
        float hue = static_cast<float>(i) / cube.size(); // 0 → 1 across all meshes

        // Convert hue → RGB with smoother, warmer tones
        float r = 0.5f + 0.5f * sinf(6.283f * (hue + 0.0f));
        float g = 0.5f + 0.5f * sinf(6.283f * (hue + 0.33f));
        float b = 0.5f + 0.5f * sinf(6.283f * (hue + 0.67f));

        // Apply slight gamma correction for depth
        r = powf(r, 1.2f);
        g = powf(g, 1.2f);
        b = powf(b, 1.2f);

        // Desaturate slightly to avoid overly bright colors
        glm::vec3 color(r, g, b);
        color = glm::mix(color, glm::vec3(0.7f), 0.15f);

        meshColors.push_back(color);
    }

    // Compute model center
    glm::vec3 center(0.0f);
    if (!model->atoms.empty())
    {
        for (const auto &atom : model->atoms)
        {
            center += glm::vec3(atom->x, atom->y, atom->z);
        }
        center /= static_cast<float>(model->atoms.size());
    }

    glm::vec3 lightPos = center + glm::vec3(1.2f, 1.0f, 2.0f);


    // Camera: start at a distance that fits the model
    float modelRadius = 50.0f;
    if (!model->atoms.empty()) {
        float maxDist = 0.0f;
        for (const auto &atom : model->atoms) {
            float d = glm::distance(center, glm::vec3(atom->x, atom->y, atom->z));
            if (d > maxDist) maxDist = d;
        }
        modelRadius = maxDist;
    }
    Camera camera(center + glm::vec3(0, 0, modelRadius * 2.2f));
    camera.SetFront(glm::normalize(center - camera.GetPosition()));
    g_camera = &camera;
    glfwSetCursorPosCallback(window, mouse_callback);

    // Add scroll-to-zoom
    auto scroll_callback = [](GLFWwindow *window, double xoffset, double yoffset) {
        if (g_camera) {
            glm::vec3 dir = g_camera->GetFront();
            g_camera->SetPosition(g_camera->GetPosition() + dir * (float)yoffset * 5.0f);
        }
    };
    glfwSetScrollCallback(window, scroll_callback);

    float lastFrame = 0.0f;
    fpsLastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        float currentFrame = glfwGetTime();
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processInput(window, camera, deltaTime);

        // Toggle fullscreen on F11 (edge-triggered)
        bool fullscreenKey = glfwGetKey(window, GLFW_KEY_F11) == GLFW_PRESS;
        if (fullscreenKey && !fullscreenKeyPrev) {
            GLFWmonitor* monitor = isFullscreen ? NULL : glfwGetPrimaryMonitor();
            if (!isFullscreen) {
                // save windowed position/size
                glfwGetWindowPos(window, &wined_x, &wined_y);
                glfwGetWindowSize(window, &wined_w, &wined_h);
                const GLFWvidmode* vm = glfwGetVideoMode(glfwGetPrimaryMonitor());
                glfwSetWindowMonitor(window, glfwGetPrimaryMonitor(), 0, 0, vm->width, vm->height, vm->refreshRate);
            } else {
                // restore
                glfwSetWindowMonitor(window, NULL, wined_x, wined_y, wined_w, wined_h, 0);
            }
            isFullscreen = !isFullscreen;
        }
        fullscreenKeyPrev = fullscreenKey;

        // Toggle mouse capture with G (edge-triggered)
        bool captureKey = glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS;
        if (captureKey && !captureKeyPrev) {
            mouseCaptured = !mouseCaptured;
            glfwSetInputMode(window, GLFW_CURSOR, mouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            // ensure we reset mouse tracking when enabling capture
            firstMouse = true;
        }
        captureKeyPrev = captureKey;

        // Toggle help printing with H
        bool helpKey = glfwGetKey(window, GLFW_KEY_H) == GLFW_PRESS;
        if (helpKey && !helpKeyPrev) {
            std::cout << "Controls:\n"
                      << "  WASDQE - Move camera\n"
                      << "  Mouse - Look (when captured)\n"
                      << "  Scroll - Zoom\n"
                      << "  G - Toggle mouse capture\n"
                      << "  F11 - Toggle fullscreen\n"
                      << "  U - Toggle unfolding\n"
                      << "  1 - Cartoon mode\n"
                      << "  2 - Ball and Stick mode\n"
                      << "  3 - Space Filling mode\n"
                      << "  4 - Backbone mode\n"
                      << "  5 - Wireframe mode\n"
                      << "  H - Toggle this help\n";
        }
        helpKeyPrev = helpKey;

        // Update FPS in window title once per second
        frameCount++;
        double now = glfwGetTime();
        if (now - fpsLastTime >= 1.0) {
            double fps = (double)frameCount / (now - fpsLastTime);
            frameCount = 0;
            fpsLastTime = now;
            std::ostringstream title;
            title << "FoldGL - " << (int)std::round(fps) << " FPS";
            if (mouseCaptured) title << " - Mouse Captured";
            if (isFullscreen) title << " - Fullscreen";
            
            // Add current mode to title
            switch (currentMode) {
                case VisualizationMode::CARTOON:
                    title << " - Cartoon";
                    break;
                case VisualizationMode::BALL_AND_STICK:
                    title << " - Ball & Stick";
                    break;
                case VisualizationMode::SPACE_FILLING:
                    title << " - Space Filling";
                    break;
                case VisualizationMode::BACKBONE:
                    title << " - Backbone";
                    break;
                case VisualizationMode::WIREFRAME:
                    title << " - Wireframe";
                    break;
            }
            
            glfwSetWindowTitle(window, title.str().c_str());
        }


        // Physics: only unfold if active
        if (unfoldingActive) {
            sim.applyPulling(1000.0f);
            sim.step(deltaTime);
        }

        // Regenerate meshes if mode changed
        if (modeChanged) {
            ca_positions = getCAPositions(*model);
            cube = ProteinVisualizer::generateMeshes(*model, currentMode, ca_positions);
            
            // Regenerate colors for new number of meshes
            meshColors.clear();
            meshColors.reserve(cube.size());
            for (size_t i = 0; i < cube.size(); ++i) {
                // For atom-based modes, use element colors
                if (currentMode == VisualizationMode::BALL_AND_STICK || 
                    currentMode == VisualizationMode::SPACE_FILLING) {
                    if (i < model->atoms.size()) {
                        meshColors.push_back(ProteinVisualizer::getElementColor(model->atoms[i]->element));
                    } else {
                        // For bonds in ball-and-stick mode
                        meshColors.push_back(glm::vec3(0.6f, 0.6f, 0.6f));
                    }
                } else {
                    // For cartoon/backbone/wireframe, use chain colors
                    float hue = static_cast<float>(i) / std::max(1.0f, (float)cube.size());
                    float r = 0.5f + 0.5f * sinf(6.283f * (hue + 0.0f));
                    float g = 0.5f + 0.5f * sinf(6.283f * (hue + 0.33f));
                    float b = 0.5f + 0.5f * sinf(6.283f * (hue + 0.67f));
                    r = powf(r, 1.2f);
                    g = powf(g, 1.2f);
                    b = powf(b, 1.2f);
                    glm::vec3 color(r, g, b);
                    color = glm::mix(color, glm::vec3(0.7f), 0.15f);
                    meshColors.push_back(color);
                }
            }
            
            modeChanged = false;
        }

        // Update mesh vertices for dynamic modes (cartoon, backbone)
        if ((currentMode == VisualizationMode::CARTOON || 
             currentMode == VisualizationMode::BACKBONE) && unfoldingActive) {
            ca_positions = sim.getCAPositions();
            std::vector<Mesh> updatedMeshes = ProteinVisualizer::generateMeshes(
                *model, currentMode, ca_positions);
            if (!updatedMeshes.empty() && !cube.empty()) {
                std::vector<Vertex> vertices = updatedMeshes[0].vertices;
                for (auto& m : cube) m.UpdateVertices(vertices);
            }
        }


    // Modern dark blue background
    glClearColor(0.07f, 0.10f, 0.18f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        meshShader.autoreload();
        meshShader.use();
        setShaderUniforms(meshShader, camera, lightPos);

        // Enable wireframe rendering for wireframe mode
        if (currentMode == VisualizationMode::WIREFRAME) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glLineWidth(2.0f);
        } else {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }

        for (size_t i = 0; i < cube.size(); ++i)
        {
            if (i < meshColors.size()) {
                meshShader.setVec3("objectColor", meshColors[i]);
            } else {
                meshShader.setVec3("objectColor", glm::vec3(0.7f, 0.7f, 0.7f));
            }
            cube[i].Draw();
        }
        
        // Reset to fill mode
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
