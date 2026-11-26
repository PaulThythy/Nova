#include "Quadtree.h"

#include <algorithm>

bool QuadBounds::Contains(const glm::vec2& point) const {
    return point.x >= x && point.x <= x + w &&
           point.y >= y && point.y <= y + h;
}

bool QuadBounds::Intersects(const QuadBounds& other) const {
    return !(other.x > x + w || other.x + other.w < x ||
             other.y > y + h || other.y + other.h < y);
}

bool QuadBounds::IntersectsCircle(const glm::vec2& center, float radius) const {
    const float closestX = std::clamp(center.x, x, x + w);
    const float closestY = std::clamp(center.y, y, y + h);
    const float dx = center.x - closestX;
    const float dy = center.y - closestY;
    return dx * dx + dy * dy <= radius * radius;
}

Quadtree::Quadtree(const QuadBounds& bounds, int capacity, int maxDepth) {
    Reset(bounds, capacity, maxDepth);
}

void Quadtree::Reset(const QuadBounds& bounds, int capacity, int maxDepth) {
    m_Capacity = std::max(1, capacity);
    m_MaxDepth = std::max(0, maxDepth);
    m_Root = std::make_unique<Node>();
    m_Root->bounds = bounds;
    m_Root->depth = 0;
    m_Root->entries.clear();
    for (auto& child : m_Root->children)
        child.reset();
}

void Quadtree::Clear() {
    if (!m_Root)
        return;
    Reset(m_Root->bounds, m_Capacity, m_MaxDepth);
}

void Quadtree::Subdivide(Node& node) {
    const float hw = node.bounds.w * 0.5f;
    const float hh = node.bounds.h * 0.5f;
    const float x = node.bounds.x;
    const float y = node.bounds.y;
    const int childDepth = node.depth + 1;

    auto makeChild = [&](float cx, float cy) {
        auto child = std::make_unique<Node>();
        child->bounds = {cx, cy, hw, hh};
        child->depth = childDepth;
        return child;
    };

    node.children[0] = makeChild(x, y);           // NW
    node.children[1] = makeChild(x + hw, y);      // NE
    node.children[2] = makeChild(x, y + hh);      // SW
    node.children[3] = makeChild(x + hw, y + hh); // SE

    std::vector<Entry> pending = std::move(node.entries);
    node.entries.clear();
    for (const Entry& e : pending) {
        bool placed = false;
        for (int i = 0; i < 4; ++i) {
            if (InsertInto(*node.children[i], e.index, e.point)) {
                placed = true;
                break;
            }
        }
        if (!placed)
            node.entries.push_back(e); // on edge / numerical boundary
    }
}

bool Quadtree::InsertInto(Node& node, std::size_t index, const glm::vec2& point) {
    if (!node.bounds.Contains(point))
        return false;

    if (node.IsLeaf()) {
        node.entries.push_back(Entry{index, point});
        if (static_cast<int>(node.entries.size()) > m_Capacity && node.depth < m_MaxDepth)
            Subdivide(node);
        return true;
    }

    for (int i = 0; i < 4; ++i) {
        if (InsertInto(*node.children[i], index, point))
            return true;
    }

    // Point on a shared edge: keep on this internal node
    node.entries.push_back(Entry{index, point});
    return true;
}

bool Quadtree::Insert(std::size_t index, const glm::vec2& point) {
    if (!m_Root)
        return false;
    return InsertInto(*m_Root, index, point);
}

void Quadtree::QueryNode(const Node& node, const glm::vec2& center, float radius,
                         std::vector<std::size_t>& out) const {
    if (!node.bounds.IntersectsCircle(center, radius))
        return;

    for (const Entry& e : node.entries) {
        const glm::vec2 d = e.point - center;
        if (glm::dot(d, d) <= radius * radius)
            out.push_back(e.index);
    }

    if (!node.IsLeaf()) {
        for (int i = 0; i < 4; ++i)
            QueryNode(*node.children[i], center, radius, out);
    }
}

void Quadtree::Query(const glm::vec2& center, float radius, std::vector<std::size_t>& out) const {
    out.clear();
    if (!m_Root || radius < 0.0f)
        return;
    QueryNode(*m_Root, center, radius, out);
}

void Quadtree::CollectBoundsNode(const Node& node, std::vector<QuadBounds>& out) const {
    out.push_back(node.bounds);
    if (!node.IsLeaf()) {
        for (int i = 0; i < 4; ++i)
            CollectBoundsNode(*node.children[i], out);
    }
}

void Quadtree::CollectBounds(std::vector<QuadBounds>& out) const {
    out.clear();
    if (!m_Root)
        return;
    CollectBoundsNode(*m_Root, out);
}