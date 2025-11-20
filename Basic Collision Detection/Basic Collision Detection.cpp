#include <SFML/Graphics.hpp>
#include <SFML/System.hpp>
#include <cmath>
#include <algorithm> // For std::clamp

// --- 1. Physics Primitives (No SFML types) ---
namespace Physics {

    struct Vec2 { float x, y; };

    struct Box {
        float x, y; // Top-left corner
        float w, h; // Width and Height
    };

    struct Disc {
        float x, y; // Center position
        float r;    // Radius
    };

    struct Plane {
        Vec2 p; // Point on plane
        Vec2 n; // Normalized normal vector
    };

    // --- 2. Math Helpers ---

    // Dot Product: Calculates the magnitude of one vector projected onto another
    float dot(Vec2 a, Vec2 b) {
        return (a.x * b.x) + (a.y * b.y);
    }

    // Distance Squared: Avoids sqrt() 
    float distSq(Vec2 a, Vec2 b) {
        float dx = a.x - b.x;
        float dy = a.y - b.y;
        return (dx * dx) + (dy * dy);
    }

    // Clamp: Constrains a value 'v' between 'min' and 'max'
    float clamp(float v, float min, float max) {
        if (v < min) return min;
        if (v > max) return max;
        return v;
    }

    // --- 3. Raw Collision Algorithms ---

    // AABB vs AABB (The "Separating Axis Theorem" simplified for axis-aligned boxes)
    bool checkBoxBox(const Box& a, const Box& b) {
        // If there is a gap on ANY axis, there is no collision
        bool gapX = (a.x + a.w < b.x) || (b.x + b.w < a.x);
        bool gapY = (a.y + a.h < b.y) || (b.y + b.h < a.y);

        return !(gapX || gapY);
    }

    // Disc vs Disc
    bool checkDiscDisc(const Disc& a, const Disc& b) {
        float rSum = a.r + b.r;
        // Compare distance squared vs radius sum squared
        return distSq({ a.x, a.y }, { b.x, b.y }) <= (rSum * rSum);
    }

    // Box vs Disc (The "Closest Point" method)
    bool checkBoxDisc(const Box& b, const Disc& d) {
        // 1. Find the point on the box closest to the disc center
        // We clamp the disc center to the box's min/max bounds
        float closestX = clamp(d.x, b.x, b.x + b.w);
        float closestY = clamp(d.y, b.y, b.y + b.h);

        // 2. Check distance from that closest point to the disc center
        return distSq({ closestX, closestY }, { d.x, d.y }) <= (d.r * d.r);
    }

    // Box vs Plane (The "Projected Radius" method)
    bool checkBoxPlane(const Box& b, const Plane& plane) {
        // Calculate half-widths (extents)
        float eX = b.w / 2.0f;
        float eY = b.h / 2.0f;

        // Calculate Box Center
        float cX = b.x + eX;
        float cY = b.y + eY;

        // Project the box extents onto the plane normal to get the "shadow" length
        // This tells us how far the box reaches along the normal direction
        float rProj = eX * std::abs(plane.n.x) + eY * std::abs(plane.n.y);

        // Calculate signed distance from Box Center to Plane
        Vec2 toCenter = { cX - plane.p.x, cY - plane.p.y };
        float dist = dot(toCenter, plane.n);

        // If distance is within the projected radius, we intersect
        return std::abs(dist) <= rProj;
    }

    // Disc vs Plane
    bool checkDiscPlane(const Disc& d, const Plane& plane) {
        Vec2 toCenter = { d.x - plane.p.x, d.y - plane.p.y };
        float dist = dot(toCenter, plane.n);
        return std::abs(dist) <= d.r;
    }
}

int main() {
    sf::RenderWindow window(sf::VideoMode({ 800, 600 }), "Raw Math Collision");
    window.setFramerateLimit(60);

    // --- Setup Visuals (SFML) ---
    // We use SFML only for drawing, but we feed it data from our Physics structs

    // Define Physics Objects
    Physics::Box staticBox = { 150.f, 150.f, 100.f, 100.f };
    Physics::Disc staticDisc = { 400.f, 450.f, 50.f };
    // 45-degree wall plane
    Physics::Plane wall = { {600.f, 300.f}, {-0.707f, -0.707f} };

    // Visual counterparts
    sf::RectangleShape visBox({ staticBox.w, staticBox.h });
    visBox.setPosition({ staticBox.x, staticBox.y });
    visBox.setFillColor(sf::Color::Green);

    sf::CircleShape visDisc(staticDisc.r);
    visDisc.setPosition({ staticDisc.x - staticDisc.r, staticDisc.y - staticDisc.r }); // SFML draws from top-left of bounding box
    visDisc.setFillColor(sf::Color::Blue);

    bool useBoxCursor = false;

    while (window.isOpen()) {
        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) window.close();
            if (event->is<sf::Event::KeyPressed>() &&
                event->getIf<sf::Event::KeyPressed>()->scancode == sf::Keyboard::Scancode::Space) {
                useBoxCursor = !useBoxCursor;
            }
        }

        // --- Update Logic ---
        sf::Vector2f mPos = static_cast<sf::Vector2f>(sf::Mouse::getPosition(window));

        // Create the dynamic physics object based on mouse
        Physics::Box cursorBox = { mPos.x - 40.f, mPos.y - 40.f, 80.f, 80.f };
        Physics::Disc cursorDisc = { mPos.x, mPos.y, 40.f };

        bool hitBox = false;
        bool hitDisc = false;
        bool hitPlane = false;

        if (useBoxCursor) {
            hitBox = Physics::checkBoxBox(staticBox, cursorBox);
            hitDisc = Physics::checkBoxDisc(cursorBox, staticDisc); // Note: Order swapped in function args for logic
            hitPlane = Physics::checkBoxPlane(cursorBox, wall);
        }
        else {
            hitBox = Physics::checkBoxDisc(staticBox, cursorDisc);
            hitDisc = Physics::checkDiscDisc(staticDisc, cursorDisc);
            hitPlane = Physics::checkDiscPlane(cursorDisc, wall);
        }

        // --- Rendering ---
        window.clear();

        // Update visual colors based on logic results
        visBox.setFillColor(hitBox ? sf::Color::Magenta : sf::Color::Green);
        visDisc.setFillColor(hitDisc ? sf::Color::Magenta : sf::Color::Blue);

        // Draw World
        window.draw(visBox);
        window.draw(visDisc);

        // Draw Plane (Visual approximation)
        sf::VertexArray line(sf::PrimitiveType::Lines, 2);
        line[0] = sf::Vertex({ 600.f + 200.f, 300.f - 200.f }, hitPlane ? sf::Color::Yellow : sf::Color::Red);
        line[1] = sf::Vertex({ 600.f - 200.f, 300.f + 200.f }, hitPlane ? sf::Color::Yellow : sf::Color::Red);
        window.draw(line);

        // Draw Cursor
        if (useBoxCursor) {
            sf::RectangleShape c({ cursorBox.w, cursorBox.h });
            c.setPosition({ cursorBox.x, cursorBox.y });
            c.setFillColor(sf::Color::Transparent);
            c.setOutlineColor(sf::Color::White);
            c.setOutlineThickness(2);
            window.draw(c);
        }
        else {
            sf::CircleShape c(cursorDisc.r);
            c.setPosition({ cursorDisc.x - cursorDisc.r, cursorDisc.y - cursorDisc.r });
            c.setFillColor(sf::Color::Transparent);
            c.setOutlineColor(sf::Color::White);
            c.setOutlineThickness(2);
            window.draw(c);
        }

        window.display();
    }
}