#include "protein_visualizer.hpp"
#include <cmath>
#include <map>
#include <algorithm>

// Constants
const float PI = 3.14159265359f;

std::vector<Mesh> ProteinVisualizer::generateMeshes(const pdb::Model& model,
                                                     VisualizationMode mode,
                                                     const std::vector<glm::vec3>& caPositions) {
    switch (mode) {
        case VisualizationMode::CARTOON:
            return generateCartoonMesh(caPositions);
        case VisualizationMode::BALL_AND_STICK:
            return generateBallAndStickMesh(model);
        case VisualizationMode::SPACE_FILLING:
            return generateSpaceFillingMesh(model);
        case VisualizationMode::BACKBONE:
            return generateBackboneMesh(caPositions);
        case VisualizationMode::WIREFRAME:
            return generateWireframeMesh(model);
        default:
            return generateCartoonMesh(caPositions);
    }
}

glm::vec3 ProteinVisualizer::getElementColor(const std::string& element) {
    static std::map<std::string, glm::vec3> colors = {
        {"C", glm::vec3(0.5f, 0.5f, 0.5f)},    // Carbon - gray
        {"N", glm::vec3(0.2f, 0.3f, 0.9f)},    // Nitrogen - blue
        {"O", glm::vec3(0.9f, 0.2f, 0.2f)},    // Oxygen - red
        {"S", glm::vec3(0.9f, 0.9f, 0.2f)},    // Sulfur - yellow
        {"P", glm::vec3(0.9f, 0.5f, 0.1f)},    // Phosphorus - orange
        {"H", glm::vec3(0.9f, 0.9f, 0.9f)},    // Hydrogen - white
        {"FE", glm::vec3(0.7f, 0.4f, 0.1f)},   // Iron - orange/brown
        {"CA", glm::vec3(0.3f, 0.8f, 0.3f)},   // Calcium - green
        {"MG", glm::vec3(0.3f, 0.8f, 0.3f)},   // Magnesium - green
        {"ZN", glm::vec3(0.5f, 0.5f, 0.7f)},   // Zinc - blue-gray
    };
    
    std::string upperElement = element;
    std::transform(upperElement.begin(), upperElement.end(), upperElement.begin(), ::toupper);
    
    auto it = colors.find(upperElement);
    if (it != colors.end()) {
        return it->second;
    }
    return glm::vec3(0.8f, 0.3f, 0.8f); // Default purple for unknown elements
}

float ProteinVisualizer::getVdWRadius(const std::string& element) {
    static std::map<std::string, float> radii = {
        {"C", 1.7f},
        {"N", 1.55f},
        {"O", 1.52f},
        {"S", 1.8f},
        {"P", 1.8f},
        {"H", 1.2f},
        {"FE", 2.0f},
        {"CA", 2.3f},
        {"MG", 1.73f},
        {"ZN", 1.39f},
    };
    
    std::string upperElement = element;
    std::transform(upperElement.begin(), upperElement.end(), upperElement.begin(), ::toupper);
    
    auto it = radii.find(upperElement);
    if (it != radii.end()) {
        return it->second;
    }
    return 1.7f; // Default carbon radius
}

std::vector<Mesh> ProteinVisualizer::generateCartoonMesh(const std::vector<glm::vec3>& caPositions) {
    std::vector<Vertex> vertices = generateTubeVertices(caPositions, 12, 1.0f, 4.5f);
    std::vector<std::vector<unsigned int>> indices = generateTubeIndices(caPositions, 12, 4.5f);
    
    std::vector<Mesh> meshes;
    meshes.reserve(indices.size());
    for (size_t i = 0; i < indices.size(); ++i) {
        if (indices[i].empty()) continue;
        meshes.emplace_back(vertices, indices[i]);
    }
    return meshes;
}

std::vector<Mesh> ProteinVisualizer::generateBallAndStickMesh(const pdb::Model& model) {
    std::vector<Mesh> meshes;
    
    // Create spheres for atoms
    int atomIdx = 0;
    for (const auto& atom : model.atoms) {
        glm::vec3 pos(atom->x, atom->y, atom->z);
        float radius = 0.3f; // Fixed small radius for ball-and-stick
        
        std::vector<Vertex> sphereVerts = generateSphereVertices(pos, radius, 12);
        std::vector<unsigned int> sphereInds = generateSphereIndices(12);
        
        if (!sphereVerts.empty() && !sphereInds.empty()) {
            meshes.emplace_back(sphereVerts, sphereInds);
        }
        atomIdx++;
    }
    
    // Create cylinders for bonds
    for (const auto& conn : model.connections) {
        if (conn->serial1 >= model.atoms.size() || conn->serial2 >= model.atoms.size()) continue;
        
        const auto& atom1 = model.atoms[conn->serial1];
        const auto& atom2 = model.atoms[conn->serial2];
        
        glm::vec3 pos1(atom1->x, atom1->y, atom1->z);
        glm::vec3 pos2(atom2->x, atom2->y, atom2->z);
        
        // Create cylinder from pos1 to midpoint
        glm::vec3 midpoint = (pos1 + pos2) * 0.5f;
        
        std::vector<Vertex> cylVerts = generateCylinderVertices(pos1, midpoint, 0.1f, 8);
        std::vector<unsigned int> cylInds = generateCylinderIndices(8);
        
        if (!cylVerts.empty() && !cylInds.empty()) {
            meshes.emplace_back(cylVerts, cylInds);
        }
        
        // Cylinder from midpoint to pos2
        cylVerts = generateCylinderVertices(midpoint, pos2, 0.1f, 8);
        if (!cylVerts.empty() && !cylInds.empty()) {
            meshes.emplace_back(cylVerts, cylInds);
        }
    }
    
    return meshes;
}

std::vector<Mesh> ProteinVisualizer::generateSpaceFillingMesh(const pdb::Model& model) {
    std::vector<Mesh> meshes;
    
    for (const auto& atom : model.atoms) {
        glm::vec3 pos(atom->x, atom->y, atom->z);
        float radius = getVdWRadius(atom->element);
        
        std::vector<Vertex> sphereVerts = generateSphereVertices(pos, radius, 16);
        std::vector<unsigned int> sphereInds = generateSphereIndices(16);
        
        if (!sphereVerts.empty() && !sphereInds.empty()) {
            meshes.emplace_back(sphereVerts, sphereInds);
        }
    }
    
    return meshes;
}

std::vector<Mesh> ProteinVisualizer::generateBackboneMesh(const std::vector<glm::vec3>& caPositions) {
    std::vector<Vertex> vertices = generateTubeVertices(caPositions, 8, 0.3f, 4.5f);
    std::vector<std::vector<unsigned int>> indices = generateTubeIndices(caPositions, 8, 4.5f);
    
    std::vector<Mesh> meshes;
    meshes.reserve(indices.size());
    for (size_t i = 0; i < indices.size(); ++i) {
        if (indices[i].empty()) continue;
        meshes.emplace_back(vertices, indices[i]);
    }
    return meshes;
}

std::vector<Mesh> ProteinVisualizer::generateWireframeMesh(const pdb::Model& model) {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    
    // Create vertices for all atoms
    for (const auto& atom : model.atoms) {
        Vertex v;
        v.Position = glm::vec3(atom->x, atom->y, atom->z);
        v.Normal = glm::vec3(0.0f, 1.0f, 0.0f);
        vertices.push_back(v);
    }
    
    // Create line indices for bonds
    for (const auto& conn : model.connections) {
        if (conn->serial1 < vertices.size() && conn->serial2 < vertices.size()) {
            indices.push_back(conn->serial1);
            indices.push_back(conn->serial2);
        }
    }
    
    std::vector<Mesh> meshes;
    if (!vertices.empty() && !indices.empty()) {
        meshes.emplace_back(vertices, indices);
    }
    return meshes;
}

// Sphere generation using UV sphere method
std::vector<Vertex> ProteinVisualizer::generateSphereVertices(const glm::vec3& center, 
                                                              float radius, 
                                                              int segments) {
    std::vector<Vertex> vertices;
    
    for (int lat = 0; lat <= segments; ++lat) {
        float theta = lat * PI / segments;
        float sinTheta = sin(theta);
        float cosTheta = cos(theta);
        
        for (int lon = 0; lon <= segments; ++lon) {
            float phi = lon * 2.0f * PI / segments;
            float sinPhi = sin(phi);
            float cosPhi = cos(phi);
            
            Vertex v;
            v.Normal = glm::vec3(cosPhi * sinTheta, cosTheta, sinPhi * sinTheta);
            v.Position = center + radius * v.Normal;
            vertices.push_back(v);
        }
    }
    
    return vertices;
}

std::vector<unsigned int> ProteinVisualizer::generateSphereIndices(int segments) {
    std::vector<unsigned int> indices;
    
    for (int lat = 0; lat < segments; ++lat) {
        for (int lon = 0; lon < segments; ++lon) {
            int first = lat * (segments + 1) + lon;
            int second = first + segments + 1;
            
            indices.push_back(first);
            indices.push_back(second);
            indices.push_back(first + 1);
            
            indices.push_back(second);
            indices.push_back(second + 1);
            indices.push_back(first + 1);
        }
    }
    
    return indices;
}

std::vector<Vertex> ProteinVisualizer::generateCylinderVertices(const glm::vec3& start,
                                                                const glm::vec3& end,
                                                                float radius,
                                                                int segments) {
    std::vector<Vertex> vertices;
    
    glm::vec3 direction = glm::normalize(end - start);
    float length = glm::length(end - start);
    
    // Find perpendicular vectors
    glm::vec3 up = glm::vec3(0, 1, 0);
    if (fabs(glm::dot(direction, up)) > 0.99f) {
        up = glm::vec3(1, 0, 0);
    }
    glm::vec3 right = glm::normalize(glm::cross(direction, up));
    glm::vec3 forward = glm::normalize(glm::cross(right, direction));
    
    // Generate vertices for two circles (start and end)
    for (int i = 0; i <= segments; ++i) {
        float theta = 2.0f * PI * float(i) / float(segments);
        glm::vec3 circleOffset = (right * cosf(theta) + forward * sinf(theta)) * radius;
        
        // Start cap
        Vertex v1;
        v1.Position = start + circleOffset;
        v1.Normal = glm::normalize(circleOffset);
        vertices.push_back(v1);
        
        // End cap
        Vertex v2;
        v2.Position = end + circleOffset;
        v2.Normal = glm::normalize(circleOffset);
        vertices.push_back(v2);
    }
    
    return vertices;
}

std::vector<unsigned int> ProteinVisualizer::generateCylinderIndices(int segments) {
    std::vector<unsigned int> indices;
    
    for (int i = 0; i < segments; ++i) {
        int curr = i * 2;
        int next = (i + 1) * 2;
        
        // Two triangles per segment
        indices.push_back(curr);
        indices.push_back(curr + 1);
        indices.push_back(next);
        
        indices.push_back(next);
        indices.push_back(curr + 1);
        indices.push_back(next + 1);
    }
    
    return indices;
}

std::vector<Vertex> ProteinVisualizer::generateTubeVertices(const std::vector<glm::vec3>& positions,
                                                            int segments,
                                                            float radius,
                                                            float maxDistance) {
    std::vector<Vertex> vertices;
    
    for (size_t i = 0; i < positions.size(); ++i) {
        glm::vec3 p = positions[i];
        glm::vec3 dir;
        
        if (i == 0)
            dir = glm::normalize(positions[i + 1] - p);
        else if (i == positions.size() - 1)
            dir = glm::normalize(p - positions[i - 1]);
        else
            dir = glm::normalize(positions[i + 1] - positions[i - 1]);
        
        glm::vec3 up = glm::vec3(0, 1, 0);
        if (fabs(glm::dot(dir, up)) > 0.99f)
            up = glm::vec3(1, 0, 0);
        glm::vec3 right = glm::normalize(glm::cross(dir, up));
        glm::vec3 normal = glm::normalize(glm::cross(right, dir));
        
        for (int j = 0; j < segments; ++j) {
            float theta = 2.0f * PI * float(j) / float(segments);
            glm::vec3 circ = (right * cosf(theta) * radius) + (normal * sinf(theta) * radius);
            Vertex v;
            v.Position = p + circ;
            v.Normal = glm::normalize(circ);
            vertices.push_back(v);
        }
    }
    
    return vertices;
}

std::vector<std::vector<unsigned int>> ProteinVisualizer::generateTubeIndices(
    const std::vector<glm::vec3>& positions,
    int segments,
    float maxDistance) {
    
    std::vector<std::vector<unsigned int>> indices(1);
    int k = 0;
    
    for (size_t i = 1; i < positions.size(); ++i) {
        float dist = glm::distance(positions[i], positions[i - 1]);
        if (dist > maxDistance) {
            indices.push_back(std::vector<unsigned int>());
            k++;
            continue;
        }
        
        for (int j = 0; j < segments; ++j) {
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
