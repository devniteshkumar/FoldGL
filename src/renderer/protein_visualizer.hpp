#pragma once

#include "mesh.hpp"
#include "../pdb/model.hpp"
#include <glm/glm.hpp>
#include <vector>

enum class VisualizationMode {
    CARTOON,          // Smooth tube through CA atoms (current implementation)
    BALL_AND_STICK,   // Spheres for atoms, cylinders for bonds
    SPACE_FILLING,    // Large spheres (van der Waals radii)
    BACKBONE,         // Thin line through CA atoms
    WIREFRAME         // Lines showing bonds
};

class ProteinVisualizer {
public:
    ProteinVisualizer() = default;
    
    // Generate meshes for a given model and visualization mode
    static std::vector<Mesh> generateMeshes(const pdb::Model& model, 
                                           VisualizationMode mode,
                                           const std::vector<glm::vec3>& caPositions);
    
    // Get element color based on atom type
    static glm::vec3 getElementColor(const std::string& element);
    
    // Get van der Waals radius for an element
    static float getVdWRadius(const std::string& element);
    
private:
    // Mode-specific mesh generation functions
    static std::vector<Mesh> generateCartoonMesh(const std::vector<glm::vec3>& caPositions);
    static std::vector<Mesh> generateBallAndStickMesh(const pdb::Model& model);
    static std::vector<Mesh> generateSpaceFillingMesh(const pdb::Model& model);
    static std::vector<Mesh> generateBackboneMesh(const std::vector<glm::vec3>& caPositions);
    static std::vector<Mesh> generateWireframeMesh(const pdb::Model& model);
    
    // Geometry generation helpers
    static std::vector<Vertex> generateSphereVertices(const glm::vec3& center, 
                                                      float radius, 
                                                      int segments = 16);
    static std::vector<unsigned int> generateSphereIndices(int segments);
    static std::vector<Vertex> generateCylinderVertices(const glm::vec3& start,
                                                        const glm::vec3& end,
                                                        float radius,
                                                        int segments = 12);
    static std::vector<unsigned int> generateCylinderIndices(int segments);
    
    // Tube generation (for cartoon mode)
    static std::vector<Vertex> generateTubeVertices(const std::vector<glm::vec3>& positions,
                                                    int segments, 
                                                    float radius,
                                                    float maxDistance);
    static std::vector<std::vector<unsigned int>> generateTubeIndices(const std::vector<glm::vec3>& positions,
                                                                       int segments,
                                                                       float maxDistance);
};
