#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <sstream>
#include <cstring>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef USE_OPENGL
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif
#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/glut.h>
#endif

// Формирование пути сохранения в каталоге output
std::string getOutputPath(const std::string& filename) {
    const std::string outputDir = "output";
    
#ifdef _WIN32
    _mkdir(outputDir.c_str());
    return outputDir + "\\" + filename;
#else
    mkdir(outputDir.c_str(), 0755);
    return outputDir + "/" + filename;
#endif
}

struct Vec3 {
    double x, y, z;
    Vec3() : x(0), y(0), z(0) {}
    Vec3(double x, double y, double z) : x(x), y(y), z(z) {}
    
    Vec3 operator+(const Vec3& v) const { return Vec3(x + v.x, y + v.y, z + v.z); }
    Vec3 operator-(const Vec3& v) const { return Vec3(x - v.x, y - v.y, z - v.z); }
    Vec3 operator*(double s) const { return Vec3(x * s, y * s, z * s); }
    double dot(const Vec3& v) const { return x * v.x + y * v.y + z * v.z; }
    Vec3 cross(const Vec3& v) const {
        return Vec3(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x);
    }
    double length() const { return std::sqrt(x * x + y * y + z * z); }
    Vec3 normalize() const {
        double len = length();
        if (len < 1e-10) return Vec3(0, 0, 1);
        return Vec3(x / len, y / len, z / len);
    }
};

struct Vertex {
    Vec3 pos;
    Vec3 normal;
    Vec3 color;
};

// Загрузка и хранение карты глубины
class DepthMap {
public:
    int width, height;
    std::vector<double> data;
    
    bool load(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Ошибка: Не удалось открыть файл: " << filename << std::endl;
            return false;
        }
        
        double heightRaw = 0.0;
        double widthRaw = 0.0;
        file.read(reinterpret_cast<char*>(&heightRaw), sizeof(double));
        file.read(reinterpret_cast<char*>(&widthRaw), sizeof(double));
        
        if (!file) {
            std::cerr << "Ошибка: Не удалось прочитать размеры карты глубины" << std::endl;
            return false;
        }
        
        height = static_cast<int>(std::round(heightRaw));
        width = static_cast<int>(std::round(widthRaw));
        
        std::cout << "Размеры карты глубины: " << height << " x " << width << std::endl;
        
        if (height <= 0 || width <= 0 || height > 10000 || width > 10000) {
            std::cerr << "Ошибка: Неверные размеры карты глубины: " << width << "x" << height << std::endl;
            return false;
        }
        
        size_t dataSize = static_cast<size_t>(height) * static_cast<size_t>(width);
        data.resize(dataSize);
        file.read(reinterpret_cast<char*>(data.data()), dataSize * sizeof(double));
        
        if (!file) {
            std::cerr << "Ошибка: Не удалось прочитать данные карты глубины" << std::endl;
            std::cerr << "Прочитано байт: " << file.gcount() << ", ожидалось: " << (dataSize * sizeof(double)) << std::endl;
            return false;
        }
        
        int nonZeroCount = 0;
        for (double val : data) {
            if (val != 0.0) nonZeroCount++;
        }
        
        std::cout << "Карта глубины загружена: " << width << "x" << height << " (" << nonZeroCount << " ненулевых значений)" << std::endl;
        return true;
    }
    
    double get(int x, int y) const {
        if (x < 0 || x >= width || y < 0 || y >= height) return 0.0;
        return data[y * width + x];
    }
};

// Построение меша из карты глубины и вычисление нормалей
class Mesh {
public:
    std::vector<Vertex> vertices;
    std::vector<std::vector<int>> faces;
    
    void generateFromDepthMap(const DepthMap& depthMap, double scaleX = 1.0, double scaleY = 1.0, double scaleZ = 1.0) {
        vertices.clear();
        faces.clear();
        
        int w = depthMap.width;
        int h = depthMap.height;
        
        std::vector<std::vector<int>> vertexIndexMap(h, std::vector<int>(w, -1));
        int vertexCount = 0;
        
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                double depth = depthMap.get(x, y);
                if (depth == 0.0) continue;
                
                Vertex v;
                v.pos = Vec3(x * scaleX, y * scaleY, depth * scaleZ);
                double dx1 = depthMap.get(x + 1, y);
                double dx2 = depthMap.get(x - 1, y);
                double dy1 = depthMap.get(x, y + 1);
                double dy2 = depthMap.get(x, y - 1);
                
                double dx = 0, dy = 0;
                if (dx1 > 0 && dx2 > 0) {
                    dx = (dx1 - dx2) * 0.5 * scaleZ / scaleX;
                } else if (dx1 > 0) {
                    dx = (dx1 - depth) * scaleZ / scaleX;
                } else if (dx2 > 0) {
                    dx = (depth - dx2) * scaleZ / scaleX;
                }
                
                if (dy1 > 0 && dy2 > 0) {
                    dy = (dy1 - dy2) * 0.5 * scaleZ / scaleY;
                } else if (dy1 > 0) {
                    dy = (dy1 - depth) * scaleZ / scaleY;
                } else if (dy2 > 0) {
                    dy = (depth - dy2) * scaleZ / scaleY;
                }
                
                Vec3 normal(-dx, -dy, 1.0);
                v.normal = normal.normalize();
                
                vertexIndexMap[y][x] = vertexCount++;
                vertices.push_back(v);
            }
        }
        
        for (int y = 0; y < h - 1; y++) {
            for (int x = 0; x < w - 1; x++) {
                int idx0 = vertexIndexMap[y][x];
                int idx1 = vertexIndexMap[y][x + 1];
                int idx2 = vertexIndexMap[y + 1][x];
                int idx3 = vertexIndexMap[y + 1][x + 1];
                
                if (idx0 >= 0 && idx1 >= 0 && idx2 >= 0) {
                    std::vector<int> face1 = {idx0, idx1, idx2};
                    faces.push_back(face1);
                }
                if (idx1 >= 0 && idx3 >= 0 && idx2 >= 0) {
                    std::vector<int> face2 = {idx1, idx3, idx2};
                    faces.push_back(face2);
                }
            }
        }
        
        std::cout << "Меш сгенерирован: " << vertices.size() << " вершин, " << faces.size() << " граней" << std::endl;
    }
    
    void computeNormals() {
        for (auto& v : vertices) {
            v.normal = Vec3(0, 0, 0);
        }
        
        for (const auto& face : faces) {
            if (face.size() >= 3) {
                Vec3 v0 = vertices[face[0]].pos;
                Vec3 v1 = vertices[face[1]].pos;
                Vec3 v2 = vertices[face[2]].pos;
                
                Vec3 edge1 = v1 - v0;
                Vec3 edge2 = v2 - v0;
                Vec3 normal = edge1.cross(edge2).normalize();
                
                for (int idx : face) {
                    vertices[idx].normal = vertices[idx].normal + normal;
                }
            }
        }
        
        for (auto& v : vertices) {
            v.normal = v.normal.normalize();
        }
    }
};

// Перечисление поддерживаемых моделей отражения
enum ReflectionModel {
    LAMBERT,
    PHONG,
    TORRANCE_SPARROW
};

// Параметры освещения и расчет цвета вершины
class LightingModel {
public:
    Vec3 lightDir;
    Vec3 viewerPos;
    double lightIntensity;
    ReflectionModel model;
    
    double phongShininess = 32.0;
    double roughness = 0.1;
    double fresnel = 0.5;
    
    Vec3 calculateColor(const Vertex& vertex, const Vec3& surfaceColor = Vec3(0.7, 0.7, 0.7)) const {
        Vec3 normal = vertex.normal.normalize();
        Vec3 L = lightDir.normalize();
        Vec3 cameraDir = (viewerPos - vertex.pos);
        double vLen = cameraDir.length();
        Vec3 V;
        if (vLen > 1e-10) {
            V = cameraDir * (1.0 / vLen);
        } else {
            V = Vec3(0, 0, 1);
        }
        
        double NdotL = std::max(0.0, normal.dot(L));
        Vec3 result;
        
        switch (model) {
            case LAMBERT: {
                double intensity = NdotL * lightIntensity;
                result = surfaceColor * intensity;
                break;
            }
            
            case PHONG: {
                Vec3 R = (normal * (2.0 * NdotL) - L).normalize();
                double RdotV = std::max(0.0, R.dot(V));
                double specular = std::pow(RdotV, phongShininess);
                double diffuse = NdotL * lightIntensity;
                double spec = specular * lightIntensity * 0.8;
                result = surfaceColor * diffuse + Vec3(1.0, 1.0, 1.0) * spec;
                break;
            }
            
            case TORRANCE_SPARROW: {
                Vec3 H = (L + V).normalize();
                double NdotH = std::max(0.0, normal.dot(H));
                double NdotV = std::max(0.0, normal.dot(V));
                double VdotH = std::max(0.0, V.dot(H));
                
                double alpha = roughness * roughness;
                double alpha2 = alpha * alpha;
                
                double tanV = std::sqrt(1.0 - NdotV * NdotV) / std::max(NdotV, 1e-10);
                double tanL = std::sqrt(1.0 - NdotL * NdotL) / std::max(NdotL, 1e-10);
                
                double GV = (NdotV < 0) ? 0 : 2.0 / (1.0 + std::sqrt(1.0 + alpha2 * tanV * tanV));
                double GL = (NdotL < 0) ? 0 : 2.0 / (1.0 + std::sqrt(1.0 + alpha2 * tanL * tanL));
                double G = GV * GL;
                
                double cosTheta = NdotH;
                double cosTheta2 = cosTheta * cosTheta;
                double cosTheta4 = cosTheta2 * cosTheta2;
                double tanTheta2 = (1.0 - cosTheta2) / std::max(cosTheta2, 1e-10);
                double D = std::exp(-tanTheta2 / alpha2) / (M_PI * alpha2 * cosTheta4);
                
                double F0 = fresnel;
                double F = F0 + (1.0 - F0) * std::pow(1.0 - VdotH, 5.0);
                
                double denominator = 4.0 * NdotV * NdotL;
                double specular = (denominator > 1e-10) ? (D * G * F) / denominator : 0.0;
                double diffuse = NdotL * (1.0 - F) * 0.8;
                
                result = surfaceColor * diffuse * lightIntensity + 
                        Vec3(1.0, 1.0, 1.0) * specular * lightIntensity;
                break;
            }
            default:
                result = surfaceColor;
        }
        return Vec3(
            std::max(0.0, std::min(1.0, result.x)),
            std::max(0.0, std::min(1.0, result.y)),
            std::max(0.0, std::min(1.0, result.z))
        );
    }
};

// Примитивный парсер JSON по ключам и массивам
class JsonParser {
public:
    static std::string getValue(const std::string& json, const std::string& key) {
        size_t dotPos = key.find('.');
        if (dotPos != std::string::npos) {
            std::string parentKey = key.substr(0, dotPos);
            std::string childKey = key.substr(dotPos + 1);
            std::string parentObj = getObject(json, parentKey);
            if (!parentObj.empty()) {
                return getValue(parentObj, childKey);
            }
            return "";
        }
        
        std::string searchKey = "\"" + key + "\"";
        size_t pos = json.find(searchKey);
        if (pos == std::string::npos) return "";
        
        pos = json.find(":", pos);
        if (pos == std::string::npos) return "";
        
        pos++;
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
        
        if (pos >= json.size()) return "";
        
        if (json[pos] == '"') {
            pos++;
            size_t end = json.find('"', pos);
            if (end != std::string::npos) {
                return json.substr(pos, end - pos);
            }
        } else if (json[pos] == '[') {
            pos++;
            size_t end = json.find(']', pos);
            if (end != std::string::npos) {
                return json.substr(pos, end - pos);
            }
        } else {
            size_t end = pos;
            while (end < json.size() && json[end] != ',' && json[end] != '}' && json[end] != ']' && json[end] != '\n') end++;
            std::string value = json.substr(pos, end - pos);
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t") + 1);
            return value;
        }
        return "";
    }
    
    static std::string getObject(const std::string& json, const std::string& key) {
        std::string searchKey = "\"" + key + "\"";
        size_t pos = json.find(searchKey);
        if (pos == std::string::npos) return "";
        
        pos = json.find(":", pos);
        if (pos == std::string::npos) return "";
        
        pos++;
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n')) pos++;
        
        if (pos >= json.size() || json[pos] != '{') return "";
        
        int braceCount = 0;
        size_t start = pos;
        for (size_t i = pos; i < json.size(); i++) {
            if (json[i] == '{') braceCount++;
            else if (json[i] == '}') {
                braceCount--;
                if (braceCount == 0) {
                    return json.substr(start, i - start + 1);
                }
            }
        }
        return "";
    }
    
    static std::vector<double> parseArray(const std::string& arrStr) {
        std::vector<double> result;
        std::istringstream iss(arrStr);
        std::string token;
        
        while (std::getline(iss, token, ',')) {
            token.erase(0, token.find_first_not_of(" \t["));
            token.erase(token.find_last_not_of(" \t]") + 1);
            try {
                result.push_back(std::stod(token));
            } catch (...) {
            }
        }
        return result;
    }
};

// Конфигурационные параметры, загружаемые из JSON
struct Config {
    std::string depthMapFile;
    Vec3 lightDirection;
    double lightIntensity;
    Vec3 viewerPosition;
    ReflectionModel reflectionModel;
    std::string exportFormat;
    std::string exportFile;
    std::string imageFile;
    int imageWidth;
    int imageHeight;
    double phongShininess;
    double roughness;
    double fresnel;
    
    bool load(const std::string& filename) {
        std::ifstream file(filename);
        if (!file) {
            std::cerr << "Ошибка открытия конфигурационного файла: " << filename << std::endl;
            return false;
        }
        
        std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        file.close();
        
        depthMapFile = JsonParser::getValue(json, "depthMap.filename");
        if (depthMapFile.empty()) {
            depthMapFile = JsonParser::getValue(json, "depthMapFile");
        }
        if (depthMapFile.empty()) {
            std::cerr << "Не найден параметр depthMap.filename или depthMapFile" << std::endl;
            return false;
        }
        
        std::string lightDirStr = JsonParser::getValue(json, "light.direction");
        if (lightDirStr.empty()) {
            lightDirStr = JsonParser::getValue(json, "lightDirection");
        }
        if (!lightDirStr.empty()) {
            auto dir = JsonParser::parseArray(lightDirStr);
            if (dir.size() >= 3) {
                lightDirection = Vec3(dir[0], dir[1], dir[2]);
            }
            } else {
            lightDirection = Vec3(0.577, 0.577, 0.577);
        }
        
        std::string intensityStr = JsonParser::getValue(json, "light.intensity");
        if (intensityStr.empty()) {
            intensityStr = JsonParser::getValue(json, "lightIntensity");
        }
        lightIntensity = intensityStr.empty() ? 1.0 : std::stod(intensityStr);
        
        std::string viewerPosStr = JsonParser::getValue(json, "viewer.position");
        if (viewerPosStr.empty()) {
            viewerPosStr = JsonParser::getValue(json, "viewerPosition");
        }
        if (!viewerPosStr.empty()) {
            auto pos = JsonParser::parseArray(viewerPosStr);
            if (pos.size() >= 3) {
                viewerPosition = Vec3(pos[0], pos[1], pos[2]);
            }
        } else {
            viewerPosition = Vec3(100, 100, 100);
        }
        
        std::string modelStr = JsonParser::getValue(json, "reflectionModel.type");
        if (modelStr.empty()) {
            modelStr = JsonParser::getValue(json, "reflectionModel");
        }
        if (modelStr == "lambert") {
            reflectionModel = LAMBERT;
        } else if (modelStr == "phong") {
            reflectionModel = PHONG;
        } else if (modelStr == "torrance-sparrow") {
            reflectionModel = TORRANCE_SPARROW;
        } else {
            reflectionModel = LAMBERT;
        }
        
        exportFormat = JsonParser::getValue(json, "export.format");
        if (exportFormat.empty()) {
            exportFormat = JsonParser::getValue(json, "exportFormat");
        }
        if (exportFormat.empty()) exportFormat = "stl";
        
        exportFile = JsonParser::getValue(json, "export.filename");
        if (exportFile.empty()) {
            exportFile = JsonParser::getValue(json, "exportFile");
        }
        if (exportFile.empty()) exportFile = "output.stl";
        
        imageFile = JsonParser::getValue(json, "image.output");
        if (imageFile.empty()) {
            imageFile = JsonParser::getValue(json, "imageFile");
        }
        if (imageFile.empty()) imageFile = "output.bmp";
        
        std::string widthStr = JsonParser::getValue(json, "image.width");
        if (widthStr.empty()) {
            widthStr = JsonParser::getValue(json, "imageWidth");
        }
        imageWidth = widthStr.empty() ? 800 : std::stoi(widthStr);
        
        std::string heightStr = JsonParser::getValue(json, "image.height");
        if (heightStr.empty()) {
            heightStr = JsonParser::getValue(json, "imageHeight");
        }
        imageHeight = heightStr.empty() ? 600 : std::stoi(heightStr);
        
        std::string shininessStr = JsonParser::getValue(json, "reflectionModel.phongShininess");
        if (shininessStr.empty()) {
            shininessStr = JsonParser::getValue(json, "phongShininess");
        }
        phongShininess = shininessStr.empty() ? 32.0 : std::stod(shininessStr);
        
        std::string roughStr = JsonParser::getValue(json, "reflectionModel.roughness");
        if (roughStr.empty()) {
            roughStr = JsonParser::getValue(json, "roughness");
        }
        roughness = roughStr.empty() ? 0.1 : std::stod(roughStr);
        
        std::string fresnelStr = JsonParser::getValue(json, "reflectionModel.fresnel");
        if (fresnelStr.empty()) {
            fresnelStr = JsonParser::getValue(json, "fresnel");
        }
        fresnel = fresnelStr.empty() ? 0.5 : std::stod(fresnelStr);
        
        return true;
    }
};

// Экспорт треугольной сетки в STL (ASCII)
void exportSTL(const Mesh& mesh, const std::string& filename) {
    std::string outputPath = getOutputPath(filename);
    std::ofstream file(outputPath);
    if (!file) {
        std::cerr << "Ошибка создания файла STL: " << outputPath << std::endl;
        return;
    }
    
    file << "solid depth_map\n";
    
    for (const auto& face : mesh.faces) {
        if (face.size() >= 3) {
            Vec3 v0 = mesh.vertices[face[0]].pos;
            Vec3 v1 = mesh.vertices[face[1]].pos;
            Vec3 v2 = mesh.vertices[face[2]].pos;
            
            Vec3 edge1 = v1 - v0;
            Vec3 edge2 = v2 - v0;
            Vec3 normal = edge1.cross(edge2).normalize();
            
            file << "  facet normal " << normal.x << " " << normal.y << " " << normal.z << "\n";
            file << "    outer loop\n";
            file << "      vertex " << v0.x << " " << v0.y << " " << v0.z << "\n";
            file << "      vertex " << v1.x << " " << v1.y << " " << v1.z << "\n";
            file << "      vertex " << v2.x << " " << v2.y << " " << v2.z << "\n";
            file << "    endloop\n";
            file << "  endfacet\n";
        }
    }
    
    file << "endsolid depth_map\n";
    file.close();
    std::cout << "STL файл сохранен: " << outputPath << std::endl;
}

// Экспорт треугольной сетки в OBJ (Wavefront)
void exportOBJ(const Mesh& mesh, const std::string& filename) {
    std::string outputPath = getOutputPath(filename);
    std::ofstream file(outputPath);
    if (!file) {
        std::cerr << "Ошибка создания файла OBJ: " << outputPath << std::endl;
        return;
    }
    
    file << "# OBJ файл из карты глубины\n";
    
    for (const auto& v : mesh.vertices) {
        file << "v " << v.pos.x << " " << v.pos.y << " " << v.pos.z << "\n";
    }
    
    for (const auto& v : mesh.vertices) {
        file << "vn " << v.normal.x << " " << v.normal.y << " " << v.normal.z << "\n";
    }
    
    for (const auto& face : mesh.faces) {
        if (face.size() >= 3) {
            file << "f";
            for (int idx : face) {
                file << " " << (idx + 1) << "//" << (idx + 1);
            }
            file << "\n";
        }
    }
    
    file.close();
    std::cout << "OBJ файл сохранен: " << outputPath << std::endl;
}

// Экспорт треугольной сетки в PLY (ASCII)
void exportPLY(const Mesh& mesh, const std::string& filename) {
    std::string outputPath = getOutputPath(filename);
    std::ofstream file(outputPath);
    if (!file) {
        std::cerr << "Ошибка создания файла PLY: " << outputPath << std::endl;
        return;
    }
    
    file << "ply\n";
    file << "format ascii 1.0\n";
    file << "element vertex " << mesh.vertices.size() << "\n";
    file << "property float x\n";
    file << "property float y\n";
    file << "property float z\n";
    file << "property float nx\n";
    file << "property float ny\n";
    file << "property float nz\n";
    file << "element face " << mesh.faces.size() << "\n";
    file << "property list uchar int vertex_indices\n";
    file << "end_header\n";
    
    for (const auto& v : mesh.vertices) {
        file << v.pos.x << " " << v.pos.y << " " << v.pos.z << " ";
        file << v.normal.x << " " << v.normal.y << " " << v.normal.z << "\n";
    }
    
    for (const auto& face : mesh.faces) {
        file << face.size();
        for (int idx : face) {
            file << " " << idx;
        }
        file << "\n";
    }
    
    file.close();
    std::cout << "PLY файл сохранен: " << outputPath << std::endl;
}

#ifdef USE_OPENGL
Mesh* g_mesh = nullptr;
LightingModel* g_lighting = nullptr;
Config* g_config = nullptr;
int g_windowWidth = 800;
int g_windowHeight = 600;
Vec3 g_meshCenter{0.0, 0.0, 0.0};
double g_meshScale = 1.0;

// Центр и масштаб модели для нормализованного отображения
void computeMeshNormalization() {
    if (!g_mesh || g_mesh->vertices.empty()) {
        g_meshCenter = Vec3(0, 0, 0);
        g_meshScale = 1.0;
        return;
    }
    
    double minX = g_mesh->vertices[0].pos.x;
    double maxX = g_mesh->vertices[0].pos.x;
    double minY = g_mesh->vertices[0].pos.y;
    double maxY = g_mesh->vertices[0].pos.y;
    double minZ = g_mesh->vertices[0].pos.z;
    double maxZ = g_mesh->vertices[0].pos.z;
    
    for (const auto& v : g_mesh->vertices) {
        minX = std::min(minX, v.pos.x);
        maxX = std::max(maxX, v.pos.x);
        minY = std::min(minY, v.pos.y);
        maxY = std::max(maxY, v.pos.y);
        minZ = std::min(minZ, v.pos.z);
        maxZ = std::max(maxZ, v.pos.z);
    }
    
    g_meshCenter.x = (minX + maxX) * 0.5;
    g_meshCenter.y = (minY + maxY) * 0.5;
    g_meshCenter.z = (minZ + maxZ) * 0.5;
    
    double spanX = std::max(1e-6, maxX - minX);
    double spanY = std::max(1e-6, maxY - minY);
    double spanZ = std::max(1e-6, maxZ - minZ);
    double maxSpan = std::max({spanX, spanY, spanZ});
    g_meshScale = 2.0 / maxSpan;
}

// Отрисовка треугольной сетки с освещением
void renderScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();
    
    if (!g_mesh || !g_lighting || !g_config) {
        return;
    }
    
    Vec3 cameraDir = g_config->viewerPosition;
    double cameraDist = cameraDir.length();
    
    if (cameraDist < 1e-10) {
        cameraDir = Vec3(0, 0, 1);
        cameraDist = 5.0;
    } else {
        cameraDir = cameraDir.normalize();
    }
    
    double azimuth = std::atan2(cameraDir.x, cameraDir.z) * 180.0 / M_PI;
    double elevation = std::asin(cameraDir.y) * 180.0 / M_PI;
    double zoom = 0.5;
    
    glTranslatef(0.0f, 0.0f, static_cast<GLfloat>(-5.0 * zoom));
    glRotatef(static_cast<GLfloat>(-elevation), 1.0f, 0.0f, 0.0f);
    glRotatef(static_cast<GLfloat>(-azimuth), 0.0f, 1.0f, 0.0f);
    glScaled(g_meshScale, g_meshScale, g_meshScale);
    glTranslated(-g_meshCenter.x, -g_meshCenter.y, -g_meshCenter.z);
    if (!g_mesh->faces.empty() && !g_mesh->vertices.empty()) {
        glBegin(GL_TRIANGLES);
        for (const auto& face : g_mesh->faces) {
            if (face.size() >= 3) {
                for (int idx : face) {
                    if (idx >= 0 && idx < (int)g_mesh->vertices.size()) {
                        const Vertex& v = g_mesh->vertices[idx];
                        Vec3 color = g_lighting->calculateColor(v);
                        glColor3d(color.x, color.y, color.z);
                        glNormal3d(v.normal.x, v.normal.y, v.normal.z);
                        glVertex3d(v.pos.x, v.pos.y, v.pos.z);
                    }
                }
            }
        }
        glEnd();
    }
}

void display() {
    renderScene();
    glutSwapBuffers();
}

// Обработка горячих клавиш (сохранение кадра, выход)
void keyboard(unsigned char key, int x, int y) {
    switch (key) {
        case 's':
        case 'S': {
            renderScene();
            glFinish();
            
            int rowSize = (g_windowWidth * 3 + 3) & ~3;
            int imageSize = rowSize * g_windowHeight;
            std::vector<unsigned char> pixels(g_windowWidth * g_windowHeight * 3);
            std::vector<unsigned char> bmpData(imageSize, 0);
            
            glReadBuffer(GL_BACK);
            glReadPixels(0, 0, g_windowWidth, g_windowHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
            
            for (int y = 0; y < g_windowHeight; y++) {
                int srcY = g_windowHeight - 1 - y;
                for (int x = 0; x < g_windowWidth; x++) {
                    int srcIdx = (srcY * g_windowWidth + x) * 3;
                    int dstIdx = y * rowSize + x * 3;
                    bmpData[dstIdx + 0] = pixels[srcIdx + 2];
                    bmpData[dstIdx + 1] = pixels[srcIdx + 1];
                    bmpData[dstIdx + 2] = pixels[srcIdx + 0];
                }
            }
            
            std::string bmpPath = getOutputPath(g_config->imageFile);
            std::ofstream bmp(bmpPath, std::ios::binary);
            if (bmp) {
                unsigned char header[54] = {0};
                header[0] = 'B'; header[1] = 'M';
                int fileSize = 54 + imageSize;
                memcpy(&header[2], &fileSize, 4);
                int offset = 54;
                memcpy(&header[10], &offset, 4);
                int infoSize = 40;
                memcpy(&header[14], &infoSize, 4);
                memcpy(&header[18], &g_windowWidth, 4);
                memcpy(&header[22], &g_windowHeight, 4);
                short planes = 1;
                memcpy(&header[26], &planes, 2);
                short bpp = 24;
                memcpy(&header[28], &bpp, 2);
                
                bmp.write((char*)header, 54);
                bmp.write((char*)bmpData.data(), imageSize);
                bmp.close();
                std::cout << "Изображение сохранено: " << bmpPath << std::endl;
            }
            
            glutPostRedisplay();
            break;
        }
        case 'q':
        case 'Q':
        case 27:
            exit(0);
            break;
    }
}

// Пересчёт матрицы проекции при изменении размеров окна
void reshape(int width, int height) {
    g_windowWidth = width;
    g_windowHeight = height;
    glViewport(0, 0, width, height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)width / height, 0.1, 1000.0);
    glMatrixMode(GL_MODELVIEW);
}

// Базовая инициализация контекста OpenGL/GLUT
void initOpenGL(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(g_windowWidth, g_windowHeight);
    glutInitWindowPosition(100, 100);
    glutCreateWindow("Depth Map Visualization");
    
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    
    glClearColor(0.1, 0.1, 0.1, 1.0);
    
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)g_windowWidth / g_windowHeight, 0.1, 100.0);
    glMatrixMode(GL_MODELVIEW);
    
    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutReshapeFunc(reshape);
    glutPostRedisplay();
}
#endif

// Точка входа: загрузка данных, экспорт и запуск визуализации
int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    std::cout << "=== Лабораторная работа №4 - Формирование изображения трехмерной поверхности ===" << std::endl;
    std::cout.flush();
    
    if (argc < 2) {
        std::cerr << "Ошибка: Не указан файл конфигурации" << std::endl;
        std::cerr << "Использование: " << argv[0] << " <config.json>" << std::endl;
        return 1;
    }
    
    std::cout << "Загрузка конфигурации из файла: " << argv[1] << std::endl;
    std::cout.flush();
    Config config;
    if (!config.load(argv[1])) {
        std::cerr << "Ошибка загрузки конфигурации" << std::endl;
        std::cerr.flush();
        return 1;
    }
    std::cout << "Конфигурация загружена успешно" << std::endl;
    std::cout.flush();
    
    std::cout << "Загрузка карты глубины из файла: " << config.depthMapFile << std::endl;
    std::cout.flush();
    DepthMap depthMap;
    if (!depthMap.load(config.depthMapFile)) {
        std::cerr << "Ошибка загрузки карты глубины" << std::endl;
        std::cerr.flush();
        return 1;
    }
    
    std::cout << "Генерация меша из карты глубины..." << std::endl;
    std::cout.flush();
    Mesh mesh;
    mesh.generateFromDepthMap(depthMap, 1.0, 1.0, 1.0);
    mesh.computeNormals();
    
    std::cout << "Настройка модели освещения..." << std::endl;
    std::cout.flush();
    LightingModel lighting;
    lighting.lightDir = config.lightDirection;
    lighting.viewerPos = config.viewerPosition;
    lighting.lightIntensity = config.lightIntensity;
    lighting.model = config.reflectionModel;
    lighting.phongShininess = config.phongShininess;
    lighting.roughness = config.roughness;
    lighting.fresnel = config.fresnel;
    
    std::string modelName;
    switch (config.reflectionModel) {
        case LAMBERT: modelName = "Ламберта"; break;
        case PHONG: modelName = "Фонга"; break;
        case TORRANCE_SPARROW: modelName = "Торенса-Сперроу"; break;
    }
    std::cout << "Модель отражения: " << modelName << std::endl;
    
    std::cout << "Вычисление цветов вершин..." << std::endl;
    for (auto& v : mesh.vertices) {
        v.color = lighting.calculateColor(v);
    }
    
    std::cout << "Экспорт модели в формате: " << config.exportFormat << std::endl;
    std::string format = config.exportFormat;
    std::transform(format.begin(), format.end(), format.begin(), ::tolower);
    
    if (format == "stl") {
        exportSTL(mesh, config.exportFile);
    } else if (format == "obj") {
        exportOBJ(mesh, config.exportFile);
    } else if (format == "ply") {
        exportPLY(mesh, config.exportFile);
    } else {
        std::cerr << "Неизвестный формат экспорта: " << format << std::endl;
        return 1;
    }
    
    std::cout << "Экспорт завершен успешно" << std::endl;
    std::cout.flush();
    
#ifdef USE_OPENGL
    std::cout << "Инициализация OpenGL..." << std::endl;
    std::cout << "Размер окна: " << config.imageWidth << "x" << config.imageHeight << std::endl;
    std::cout << "Управление:" << std::endl;
    std::cout << "  S - сохранить изображение в BMP" << std::endl;
    std::cout << "  Q или ESC - выход" << std::endl;
    std::cout.flush();
    
    g_mesh = &mesh;
    g_lighting = &lighting;
    g_config = &config;
    g_windowWidth = config.imageWidth;
    g_windowHeight = config.imageHeight;
    
    computeMeshNormalization();
    
    initOpenGL(argc, argv);
    
    std::cout << "OpenGL инициализирован. Запуск главного цикла..." << std::endl;
    std::cout.flush();
    
    glutMainLoop();
    std::cout << "Главный цикл завершен" << std::endl;
#else
    std::cout << "OpenGL не включен. Используйте -DUSE_OPENGL для визуализации." << std::endl;
    std::cout << "Модель экспортирована в файл: " << config.exportFile << std::endl;
    std::cout.flush();
#endif
    
    std::cout << "Программа завершена успешно" << std::endl;
    return 0;
}

