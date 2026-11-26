#ifndef QUADTREE_H
#define QUADTREE_H

#include <cstddef>
#include <memory>
#include <vector>

#include <glm/glm.hpp>

/** Axis-aligned rectangle in world space (top-left origin, y down). */
struct QuadBounds {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    bool Contains(const glm::vec2& point) const;
    bool Intersects(const QuadBounds& other) const;
    bool IntersectsCircle(const glm::vec2& center, float radius) const;
};

/**
 * Point quadtree storing external indices (e.g. into a particle array).
 * Renderer / API agnostic — safe to reuse from SDL or Vulkan layers.
 *
 * Subdivision triggers when a leaf exceeds `capacity`, until `maxDepth`.
 */
class Quadtree {
public:
    Quadtree() = default;
    Quadtree(const QuadBounds& bounds, int capacity, int maxDepth);

    void Reset(const QuadBounds& bounds, int capacity, int maxDepth);
    void Clear();

    /** Insert a point identified by an external index. */
    bool Insert(std::size_t index, const glm::vec2& point);

    /** Gather indices whose points lie inside the query circle. */
    void Query(const glm::vec2& center, float radius, std::vector<std::size_t>& out) const;

    /** All node rectangles (for debug drawing). */
    void CollectBounds(std::vector<QuadBounds>& out) const;

    int Capacity() const { return m_Capacity; }
    int MaxDepth() const { return m_MaxDepth; }

private:
    struct Entry {
        std::size_t index = 0;
        glm::vec2 point{0.0f};
    };

    struct Node {
        QuadBounds bounds;
        int depth = 0;
        std::vector<Entry> entries;
        std::unique_ptr<Node> children[4]; // NW, NE, SW, SE

        bool IsLeaf() const { return children[0] == nullptr; }
    };

    void Subdivide(Node& node);
    bool InsertInto(Node& node, std::size_t index, const glm::vec2& point);
    void QueryNode(const Node& node, const glm::vec2& center, float radius,
                   std::vector<std::size_t>& out) const;
    void CollectBoundsNode(const Node& node, std::vector<QuadBounds>& out) const;

    std::unique_ptr<Node> m_Root;
    int m_Capacity = 4;
    int m_MaxDepth = 8;
};

#endif // QUADTREE_H