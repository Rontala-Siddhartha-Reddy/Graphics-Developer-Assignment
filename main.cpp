#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_opengl.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Vec { double x, y; };
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }
Vec operator*(Vec a, double k) { return {a.x * k, a.y * k}; }
double length(Vec a) { return std::hypot(a.x, a.y); }
using Points = std::vector<Vec>;

Points readPoints(const char* path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Could not open the points file. Check its name and path.");
    Points points;
    std::string line;
    for (int row = 1; std::getline(input, line); ++row) {
        if (row == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        std::istringstream in(line);
        Vec p;
        char comma, extra;
        if (!(in >> p.x >> comma >> p.y) || comma != ',' || (in >> extra)
            || !std::isfinite(p.x) || !std::isfinite(p.y))
            throw std::runtime_error("Expected x,y on line " + std::to_string(row));
        if (points.empty() || length(p - points.back()) > 0) points.push_back(p);
    }
    if (points.size() < 2) throw std::runtime_error("The curve needs at least two different points.");
    return points;
}

struct Section {
    Vec center, left, right;
    double textureU;
};
using Ribbon = std::vector<Section>;

Ribbon buildRibbon(const Points& points, double width) {
    constexpr int samplesPerSegment = 48;
    Ribbon road;
    double distanceAlongRoad = 0;

    for (size_t i = 0; i + 1 < points.size(); ++i) {
        Vec start = points[i];
        Vec end = points[i + 1];

        // At either end of the file, extend the last straight step to get a tangent.
        Vec before = i == 0 ? start * 2 - end : points[i - 1];
        Vec after = i + 2 == points.size() ? end * 2 - start : points[i + 2];
        Vec startTangent = (end - before) * 0.5;
        Vec endTangent = (after - start) * 0.5;

        // These coefficients give the cubic its two endpoints and their tangents.
        Vec quadratic = (end - start) * 3 - startTangent * 2 - endTangent;
        Vec cubic = (start - end) * 2 + startTangent + endTangent;

        // Adjacent segments share an endpoint. Add that point only once.
        int firstSample = i == 0 ? 0 : 1;
        for (int sample = firstSample; sample <= samplesPerSegment; ++sample) {
            double t = double(sample) / samplesPerSegment;
            Vec center = start + (startTangent + (quadratic + cubic * t) * t) * t;
            Vec tangent = startTangent + quadratic * (2 * t) + cubic * (3 * t * t);
            if (length(tangent) == 0) tangent = end - start;

            Vec across = {-tangent.y, tangent.x};
            Vec halfWidth = across * (0.5 * width / length(across));
            if (!road.empty()) distanceAlongRoad += length(center - road.back().center);
            road.push_back({center, center + halfWidth, center - halfWidth, distanceAlongRoad / width});
        }
    }
    return road;
}

using Pixbuf = std::unique_ptr<GdkPixbuf, decltype(&g_object_unref)>;
GLuint loadTexture(const char* path) {
    GError* err = nullptr;
    Pixbuf src(gdk_pixbuf_new_from_file(path, &err), g_object_unref);
    if (!src) {
        std::string message = err ? err->message : "Cannot read texture.";
        if (err) g_error_free(err);
        throw std::runtime_error(message);
    }
    Pixbuf rgba(gdk_pixbuf_add_alpha(src.get(), false, 0, 0, 0), g_object_unref);
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, gdk_pixbuf_get_rowstride(rgba.get()) / 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, gdk_pixbuf_get_width(rgba.get()),
                 gdk_pixbuf_get_height(rgba.get()), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 gdk_pixbuf_get_pixels(rgba.get()));
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL could not upload this texture.");
    return id;
}

void vertex(Vec p) { glVertex2d(p.x, p.y); }
void drawCenterline(const Points& points, const Ribbon& road) {
    glColor3f(0.32f, 0.76f, 0.74f);
    glLineWidth(2);
    glBegin(GL_LINE_STRIP);
    for (const auto& section : road) vertex(section.center);
    glEnd();

    glColor3f(1, 0.77f, 0.38f);
    glPointSize(9);
    glBegin(GL_POINTS);
    for (Vec point : points) vertex(point);
    glEnd();
}

void drawRoad(const Ribbon& road, bool wireframe) {
    if (wireframe) {
        glColor3f(0.48f, 0.85f, 0.81f);
        glLineWidth(1);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    } else {
        glColor3f(1, 1, 1);
        glEnable(GL_TEXTURE_2D);
    }
    glBegin(GL_TRIANGLE_STRIP);
    for (const auto& section : road) {
        glTexCoord2d(section.textureU, 0);
        vertex(section.left);
        glTexCoord2d(section.textureU, 1);
        vertex(section.right);
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

void draw(const Points& points, const Ribbon& road, int width, int height, bool wireframe) {
    glClearColor(0.055f, 0.085f, 0.11f, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    Vec low = road.front().left;
    Vec high = low;
    for (const auto& section : road) {
        for (Vec edge : {section.left, section.right}) {
            low = {std::min(low.x, edge.x), std::min(low.y, edge.y)};
            high = {std::max(high.x, edge.x), std::max(high.y, edge.y)};
        }
    }

    // Use the same scale in both panels so the two paths line up.
    int panelWidth = width / 2;
    double scale = 1.18 * std::max((high.x - low.x) / panelWidth, (high.y - low.y) / height);
    Vec middle = (low + high) * 0.5;
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(middle.x - panelWidth * scale / 2, middle.x + panelWidth * scale / 2,
            middle.y - height * scale / 2, middle.y + height * scale / 2, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glViewport(0, 0, panelWidth, height);
    drawCenterline(points, road);
    glViewport(panelWidth, 0, panelWidth, height);
    drawRoad(road, wireframe);

    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glColor3f(0.19f, 0.25f, 0.29f);
    glLineWidth(1);
    glBegin(GL_LINES);
    glVertex2d(0, -1);
    glVertex2d(0, 1);
    glEnd();
}

void saveFrame(int w, int h) {
    Pixbuf frame(gdk_pixbuf_new(GDK_COLORSPACE_RGB, true, 8, w, h), g_object_unref);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, gdk_pixbuf_get_pixels(frame.get()));
    // OpenGL reads from the bottom row. PNG images start at the top.
    Pixbuf upright(gdk_pixbuf_flip(frame.get(), false), g_object_unref);
    GError* err = nullptr;
    if (!gdk_pixbuf_save(upright.get(), "output.png", "png", &err, nullptr)) {
        std::string msg = err->message;
        g_error_free(err);
        throw std::runtime_error(msg);
    }
}

int main(int argc, char** argv) {
    try {
        if (argc != 4) throw std::runtime_error("Usage: spline <points.txt> <texture.png or .jpg> <positive width>");
        Points points = readPoints(argv[1]);
        size_t used = 0;
        double width = std::stod(argv[3], &used);
        if (argv[3][used] || !std::isfinite(width) || width <= 0)
            throw std::runtime_error("Width must be a positive finite number.");
        Ribbon mesh = buildRibbon(points, width);
        SDL_SetMainReady();
        if (SDL_Init(SDL_INIT_VIDEO) != 0) throw std::runtime_error(SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        SDL_Window* win = SDL_CreateWindow("Catmull-Rom spline and road   |   W: show or hide mesh",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1120, 640, SDL_WINDOW_OPENGL);
        if (!win) throw std::runtime_error(SDL_GetError());
        SDL_GLContext ctx = SDL_GL_CreateContext(win);
        if (!ctx) throw std::runtime_error(SDL_GetError());
        GLuint texture = loadTexture(argv[2]);
        int w, h;
        SDL_GL_GetDrawableSize(win, &w, &h);
        bool wireframe = false;
        draw(points, mesh, w, h, wireframe);
        saveFrame(w, h);
        SDL_GL_SwapWindow(win);
        std::cout << points.size() << " control points, " << 2 * (mesh.size() - 1)
                  << " triangles. Saved output.png. Close the window to exit.\n";
        if (std::string(SDL_GetCurrentVideoDriver()) != "offscreen") {
            SDL_Event e;
            while (SDL_WaitEvent(&e) && e.type != SDL_QUIT) {
                bool toggleMesh = e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_w && !e.key.repeat;
                if (toggleMesh) wireframe = !wireframe;
                if (toggleMesh || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED)) {
                    draw(points, mesh, w, h, wireframe);
                    SDL_GL_SwapWindow(win);
                }
            }
        }
        glDeleteTextures(1, &texture);
        SDL_GL_DeleteContext(ctx);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        SDL_Quit();
        return 1;
    }
}
