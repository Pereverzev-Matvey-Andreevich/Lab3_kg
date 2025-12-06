#include <vector>
#include <iostream>
#include "tgaimage.h"
#include "model.h"
#include "geometry.h"
#include "shader.h"
#include "camera.h"

const int width = 400;
const int height = 400;
const int depth = 255;

Vec3f light_dir(0, 1, 1);
Vec3f center(0, -10, 0);
Vec3f up(0, 1, 0);

Model* model = NULL;

Vec3f barycentric(Vec2f A, Vec2f B, Vec2f C, Vec2f P) {
    Vec3f s[2];
    for (int i = 2; i--; ) {
        s[i][0] = C[i] - A[i];
        s[i][1] = B[i] - A[i];
        s[i][2] = A[i] - P[i];
    }
    Vec3f u = cross(s[0], s[1]);
    if (std::abs(u[2]) > 1e-2)
        return Vec3f(1.f - (u.x + u.y) / u.z, u.y / u.z, u.x / u.z);
    return Vec3f(-1, 1, 1);
}

void triangle_safe(Vec4f* pts, Vec3f* norms, TGAImage& image, int* zbuf) {
    Vec2f proj[3];

    for (int i = 0; i < 3; i++) {
        proj[i].x = pts[i][0];
        proj[i].y = pts[i][1];
    }

    float minx = std::max(0.f, std::min({ proj[0].x, proj[1].x, proj[2].x }));
    float maxx = std::min((float)image.get_width() - 1, std::max({ proj[0].x, proj[1].x, proj[2].x }));
    float miny = std::max(0.f, std::min({ proj[0].y, proj[1].y, proj[2].y }));
    float maxy = std::min((float)image.get_height() - 1, std::max({ proj[0].y, proj[1].y, proj[2].y }));

    int ixmin = floor(minx), ixmax = ceil(maxx);
    int iymin = floor(miny), iymax = ceil(maxy);
    if (ixmin > ixmax || iymin > iymax) return;

    Vec2f A = proj[0], B = proj[1], C = proj[2];

    for (int x = ixmin; x <= ixmax; x++) {
        for (int y = iymin; y <= iymax; y++) {
            Vec3f bc = barycentric(A, B, C, Vec2f(x, y));
            if (bc.x < 0 || bc.y < 0 || bc.z < 0) continue;

            float z = pts[0][2] * bc.x +
                pts[1][2] * bc.y +
                pts[2][2] * bc.z;

            int idx = x + y * image.get_width();
            if (z > zbuf[idx]) {
                zbuf[idx] = z;

                Vec3f normal =
                    norms[0] * bc.x +
                    norms[1] * bc.y +
                    norms[2] * bc.z;
                normal.normalize();

                float intensity = std::max(0.f, normal * light_dir);

                unsigned char c = intensity * 255;
                image.set(x, y, TGAColor(c, c, c, 255));
            }
        }
    }
}




int main(int argc, char** argv) {
    model = new Model("obj/sponza.obj");
    light_dir.normalize();

    Vec3f eye_position(0.01, 1, 0);
    
    Camera camera(eye_position, center, up);
    
    Matrix model_matrix = Matrix::identity();
    float scale = 0.001f;
    for (int i = 0; i < 3; i++) {
        model_matrix[i][i] = scale;
    }
    Matrix view_matrix = camera.lookat(eye_position, center, up);
    Matrix proj_matrix = camera.proj(eye_position, center);
    Matrix viewport_matrix = camera.viewportMatrix(width / 8, height / 8, width * 3 / 4, height * 3 / 4, depth);

    TGAImage image(width, height, TGAImage::RGB);
    int* zbuffer = new int[width * height];
    std::fill(zbuffer, zbuffer + width * height, std::numeric_limits<int>::min());

    SimpleShader shader;
    shader.setModel(model);
    shader.setModelMatrix(model_matrix);
    shader.setViewMatrix(view_matrix);
    shader.setProjMatrix(proj_matrix);
    shader.setViewportMatrix(viewport_matrix);
    shader.setLightDir(light_dir);

    for (int i = 0; i < model->nfaces(); i++) {
        Vec4f screen_coords[3];
        Vec3f norms[3];

        for (int j = 0; j < 3; j++) {
            screen_coords[j] = shader.vertex(i, j);
            norms[j] = model->normal(i, j); // если normal() даёт нормаль вершины
        }
        triangle_safe(screen_coords, norms, image, zbuffer);
        if (i % 100 == 0) std::cout << i << std::endl;
    }

    image.flip_vertically();
    image.write_tga_file("output.tga");

    delete model;
    return 0;
}