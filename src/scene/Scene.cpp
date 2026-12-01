#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "Scene.h"
#include <glm/gtc/matrix_transform.hpp>
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <limits>
#include <cmath>

glm::mat4 SceneObject::getModelMatrix() const {
    glm::mat4 m(1.0f);
    m = glm::translate(m, position);
    m = glm::rotate(m, glm::radians(rotationDeg.x), glm::vec3(1, 0, 0));
    m = glm::rotate(m, glm::radians(rotationDeg.y), glm::vec3(0, 1, 0));
    m = glm::rotate(m, glm::radians(rotationDeg.z), glm::vec3(0, 0, 1));
    m = glm::scale(m, scale);
    return m;
}

AABB SceneObject::getWorldAABB() const {
    glm::vec3 half = glm::abs(scale) * 0.5f;
    return { position - half, position + half };
}

void Scene::init() {
    float verts[] = {
        -0.5f,-0.5f,-0.5f,  0, 0,-1, 0,0,   0.5f,-0.5f,-0.5f,  0, 0,-1, 1,0,   0.5f, 0.5f,-0.5f,  0, 0,-1, 1,1,
         0.5f, 0.5f,-0.5f,  0, 0,-1, 1,1,  -0.5f, 0.5f,-0.5f,  0, 0,-1, 0,1,  -0.5f,-0.5f,-0.5f,  0, 0,-1, 0,0,

        -0.5f,-0.5f, 0.5f,  0, 0, 1, 0,0,   0.5f,-0.5f, 0.5f,  0, 0, 1, 1,0,   0.5f, 0.5f, 0.5f,  0, 0, 1, 1,1,
         0.5f, 0.5f, 0.5f,  0, 0, 1, 1,1,  -0.5f, 0.5f, 0.5f,  0, 0, 1, 0,1,  -0.5f,-0.5f, 0.5f,  0, 0, 1, 0,0,

        -0.5f, 0.5f, 0.5f, -1, 0, 0, 1,0,  -0.5f, 0.5f,-0.5f, -1, 0, 0, 1,1,  -0.5f,-0.5f,-0.5f, -1, 0, 0, 0,1,
        -0.5f,-0.5f,-0.5f, -1, 0, 0, 0,1,  -0.5f,-0.5f, 0.5f, -1, 0, 0, 0,0,  -0.5f, 0.5f, 0.5f, -1, 0, 0, 1,0,

         0.5f, 0.5f, 0.5f,  1, 0, 0, 1,0,   0.5f, 0.5f,-0.5f,  1, 0, 0, 1,1,   0.5f,-0.5f,-0.5f,  1, 0, 0, 0,1,
         0.5f,-0.5f,-0.5f,  1, 0, 0, 0,1,   0.5f,-0.5f, 0.5f,  1, 0, 0, 0,0,   0.5f, 0.5f, 0.5f,  1, 0, 0, 1,0,

        -0.5f,-0.5f,-0.5f,  0,-1, 0, 0,1,   0.5f,-0.5f,-0.5f,  0,-1, 0, 1,1,   0.5f,-0.5f, 0.5f,  0,-1, 0, 1,0,
         0.5f,-0.5f, 0.5f,  0,-1, 0, 1,0,  -0.5f,-0.5f, 0.5f,  0,-1, 0, 0,0,  -0.5f,-0.5f,-0.5f,  0,-1, 0, 0,1,

        -0.5f, 0.5f,-0.5f,  0, 1, 0, 0,1,   0.5f, 0.5f,-0.5f,  0, 1, 0, 1,1,   0.5f, 0.5f, 0.5f,  0, 1, 0, 1,0,
         0.5f, 0.5f, 0.5f,  0, 1, 0, 1,0,  -0.5f, 0.5f, 0.5f,  0, 1, 0, 0,0,  -0.5f, 0.5f,-0.5f,  0, 1, 0, 0,1
    };

    unitCubeVertices.clear();
    unitCubeNormals.clear();
    unitCubeUVs.clear();
    for (int i = 0; i < 36; ++i) {
        unitCubeVertices.emplace_back(verts[i*8+0], verts[i*8+1], verts[i*8+2]);
        unitCubeNormals.emplace_back(verts[i*8+3], verts[i*8+4], verts[i*8+5]);
        unitCubeUVs.emplace_back(verts[i*8+6], verts[i*8+7]);
    }

    glGenVertexArrays(1, &cubeVAO);
    glGenBuffers(1, &cubeVBO);
    glBindVertexArray(cubeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    texParedIzqPiso2       = loadTexture2D("assets/textures/pared_izq_piso2.jpg");
    texParedDerPiso2       = loadTexture2D("assets/textures/pared_der_piso2.jpg");
    texPisoPiso2           = loadTexture2D("assets/textures/piso_piso2.jpg");
    texTechoPiso2          = loadTexture2D("assets/textures/techo_piso2.jpg");
    texPuertaPiso2         = loadTexture2D("assets/textures/puerta_piso2.jpg");
    texCartel2Piso         = loadTexture2D("assets/textures/cartel_2piso.jpg");
    texHallEscaleraPiso2   = loadTexture2D("assets/textures/hall_escalera_piso2.jpg");
    texMuroMaderaHallPiso2 = loadTexture2D("assets/textures/muro_madera_hall_piso2.jpg");
    texPanelInfoPiso2      = loadTexture2D("assets/textures/panel_info_piso2.jpg");
    texExtintorSenalPiso2  = loadTexture2D("assets/textures/extintor_senal_piso2.jpg");
    texPisoPiso3           = loadTexture2D("assets/textures/piso_piso3.jpg");
    if (texPisoPiso3 != 0) {
        glBindTexture(GL_TEXTURE_2D, texPisoPiso3);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    texPizarraHorariosPiso3 = loadTexture2D("assets/textures/pizarra_horarios_piso3.jpg");
    texLetreroDptoInfo     = loadTexture2D("assets/textures/letrero_dpto_informatica.jpg");
    texPuertaPiso3         = loadTexture2D("assets/textures/puerta_piso3.jpg");
    texCartelAforoPiso3    = loadTexture2D("assets/textures/cartel_aforo_piso3.jpg");
    texPlacaPromo[0]       = loadTexture2D("assets/textures/placa_promo_1.jpg");
    texPlacaPromo[1]       = loadTexture2D("assets/textures/placa_promo_2.jpg");
    texPlacaPromo[2]       = loadTexture2D("assets/textures/placa_promo_3.jpg");
    texPlacaPromo[3]       = loadTexture2D("assets/textures/placa_promo_4.jpg");

    buildRealEnvironment();
}

unsigned int Scene::loadTexture2D(const std::string& path) {
    int w = 0, h = 0, ch = 0;
    stbi_set_flip_vertically_on_load(true);
    std::string resolvedPath = path;
    unsigned char* data = nullptr;
    const char* prefixes[] = {"", "../", "../../", "GemeloDigital_CG2026/"};
    for (const char* pre : prefixes) {
        resolvedPath = std::string(pre) + path;
        data = stbi_load(resolvedPath.c_str(), &w, &h, &ch, 0);
        if (data) break;
    }
    if (!data) {
        std::cerr << "[Scene] ERROR cargando textura: " << path << std::endl;
        return 0;
    }

    unsigned int texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    GLenum fmt = (ch == 4) ? GL_RGBA : ((ch == 1) ? GL_RED : GL_RGB);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(data);

    std::cout << "[Scene] Textura cargada: " << resolvedPath << " (" << w << "x" << h << ", ID=" << texID << ")" << std::endl;
    return texID;
}

void Scene::buildRealEnvironment() {
    objects.clear();
    int nextId = 1;
    auto classifyMaterial = [](const std::string& n) -> int {
        auto has = [&](const char* k) { return n.find(k) != std::string::npos; };
        // 5 = Luminaria blanca emisiva
        if (has("Luminaria_") && !has("Carcasa_")) {
            return 5;
        }
        // 2 = Madera (barandas Escalera 01, marcos madera, puertas, bancas, tabique madera oeste, muebles madera)
        if (has("Baranda_Esc01") || has("Banca_Piso3") || has("Tabique_Madera_Oeste") ||
            has("Marco_Piso2_") || has("Marco_Piso3_") || has("Marco_Letrero_Dpto") ||
            has("Muro_Madera") || has("Revestimiento_Madera") || has("Mesita_Pizarra") ||
            (has("Puerta_") && !has("Puerta_Ascensor")) || has("Carpeta_") ||
            has("Escritorio_") || has("Mesa_Reunion") || has("Mostrador_") ||
            has("Estante_Deposito") || has("Modulo_EFIN")) {
            return 2;
        }
        // 0 = Senaletica de salida (verde/blanco limpio, sin tinte azulado de vidrio)
        if (has("Senal_Salida_") && !has("_Marco")) {
            return 0;
        }
        // 3 = Vidrio / Metal
        if (has("Vidrio_") || has("Mampara_") || has("Dispensador_Bidon") || has("Perno_") ||
            has("Puerta_Ascensor") || has("Monitor_") || has("Baranda_") ||
            has("Manija_") || has("Reja_") || has("Bandeja_") || has("Tuberia_") ||
            has("Soporte_") || has("Carcasa_") || has("Modulo_Ascensor") || has("Archivador_") ||
            has("Estante_OfiLab") || has("Valvula") || has("Manguera") ||
            has("PieIzq") || has("PieDer") || has("Marco_")) {
            return 3;
        }
        // 1 = Piso ceramico / Terrazo (losetas solo en caras horizontales abs(norm.y) > 0.7)
        if (has("Piso_") || has("Pasillo_") || has("Losa_") || has("Descanso_") ||
            has("Ruta_") || has("Zona_Segura") || has("Escalon_")) {
            return 1;
        }
        // 0 = Concreto / Pared / Zocalo / Contrazocalo / Techo / Porticos / Plantas / Tachos
        return 0;
    };

    auto add = [&](const std::string& name, const std::string& room, glm::vec3 pos, glm::vec3 scl, glm::vec3 col,
                   bool collider = true, bool dyn = false, unsigned int texId = 0,
                   glm::vec3 rotDeg = {0.0f, 0.0f, 0.0f}, glm::vec2 uvScl = {1.0f, 1.0f}, float alpha = 1.0f) {
        SceneObject o;
        o.id = nextId++;
        o.name = name;
        o.roomTag = room;
        o.position = pos;
        o.rotationDeg = rotDeg;
        o.scale = scl;
        o.color = col;
        o.alpha = alpha;
        o.textureID = texId;
        o.uvScale = uvScl;
        o.materialType = classifyMaterial(name);
        o.isCollider = collider;
        o.isDynamicObstacle = dyn;
        objects.push_back(o);
    };

    const float Y3      = 6.4f;  // 3er Piso: Escuela de Informatica (ultimo piso)
    const float Y2      = 3.2f;  // 2do Piso: Hall intermedio
    const float Y1      = 0.0f;  // 1er Piso: Planta baja / Salida final
    const float wallH   = 3.2f;
    const float wallT   = 0.20f;
    const float doorW   = 1.4f;
    const float doorH   = 2.3f;
    const float lintelH = wallH - doorH;
    const float lintelY = Y3 + doorH + lintelH * 0.5f;

    glm::vec3 wallGray     = {0.796f, 0.788f, 0.785f}; // Crema superior arquitectonico del 3er piso (muestreado de geometry_0)
    glm::vec3 p3BaseDark   = {0.28f, 0.29f, 0.30f}; // Contrazocalo gris oscuro (0.08m pegado al piso)
    glm::vec3 p3DadoBeige  = {0.736f, 0.724f, 0.707f}; // Zocalo inferior beige/gris (hasta 1.25m, muestreado de geometry_0)
    glm::vec3 p3WallCream  = {0.796f, 0.788f, 0.785f}; // Pared superior crema (1.25m..3.20m, muestreado de geometry_0)
    glm::vec3 p3CeilMatte  = {0.85f, 0.85f, 0.84f}; // Techo cerrado gris claro/blanco mate
    glm::vec3 p3PorticoCol = {0.78f, 0.78f, 0.77f}; // Porticos (columnas + vigas transversales)
    glm::vec3 p3FloorGray  = {0.746f, 0.740f, 0.729f}; // Piso claro del 3er piso (muestreado de geometry_0)
    glm::vec3 p3DoorWood   = {0.541f, 0.424f, 0.385f}; // Marcos y puertas madera marron (muestreado de geometry_0)
    glm::vec3 p3BenchWood  = {0.65f, 0.35f, 0.18f}; // Bancas de madera del pasillo
    glm::vec3 p3PotCol     = {0.62f, 0.52f, 0.25f}; // Macetas conicas
    glm::vec3 p3GlassCol   = {0.62f, 0.74f, 0.78f}; // Vidrio translucido de mampara y tragaluces
    glm::vec3 p3AlumGray   = {0.76f, 0.78f, 0.80f}; // Aluminio gris claro de mampara
    glm::vec3 escOchreWall = {0.84f, 0.67f, 0.34f}; // Muros amarillo ocre de Escalera 01
    glm::vec3 escTerrazzo  = {0.72f, 0.71f, 0.68f}; // Peldanos gris terrazo de Escalera 01
    glm::vec3 escRailWood  = {0.35f, 0.22f, 0.14f}; // Barandas madera oscura de Escalera 01
    glm::vec3 partWall     = {0.796f, 0.788f, 0.785f};
    glm::vec3 panelBlue    = {0.796f, 0.788f, 0.785f}; // Muros exteriores crema arquitectonico
    glm::vec3 floorGray    = {0.74f, 0.74f, 0.72f};
    glm::vec3 groundGray   = {0.42f, 0.44f, 0.46f};
    glm::vec3 floorBlue    = {0.72f, 0.71f, 0.68f};
    glm::vec3 doorWood     = {0.42f, 0.20f, 0.12f};
    glm::vec3 deskWood     = {0.58f, 0.40f, 0.23f};
    glm::vec3 pcDeskCol    = {0.36f, 0.40f, 0.46f};
    glm::vec3 monitorCol   = {0.14f, 0.16f, 0.20f};
    glm::vec3 stairOrg     = {0.72f, 0.71f, 0.68f};
    glm::vec3 exitGreen    = {0.14f, 0.68f, 0.28f};
    glm::vec3 signCyan     = {0.15f, 0.65f, 0.92f};
    glm::vec3 elevGray     = {0.52f, 0.54f, 0.57f};
    glm::vec3 boardGreen   = {0.16f, 0.36f, 0.24f};
    glm::vec3 railMetal    = {0.32f, 0.35f, 0.38f};

    // Paredes en dos tonos en el 3er piso: contrazocalo gris oscuro (0.08m), zocalo beige/gris (hasta 1.25m) y crema superior
    auto addWallX = [&](const std::string& name, const std::string& room, float x1, float x2, float z, glm::vec3 col, float h = 3.2f, float baseY = 6.4f, bool collider = true) {
        float len = x2 - x1;
        if (len <= 0.02f) return;
        if (std::abs(baseY - Y3) < 0.05f && h >= 2.8f) {
            const float czH   = 0.08f; // 6.40 -> 6.48
            const float dadoH = 1.25f - czH; // 6.48 -> 7.65
            const float topH  = h - 1.25f;   // 7.65 -> 9.60
            add(name + "_Contrazocalo", room, {(x1 + x2) * 0.5f, baseY + czH * 0.5f, z}, {len, czH, wallT + 0.02f}, p3BaseDark, false);
            add(name + "_Zocalo",       room, {(x1 + x2) * 0.5f, baseY + czH + dadoH * 0.5f, z}, {len, dadoH, wallT}, p3DadoBeige, collider);
            add(name,                   room, {(x1 + x2) * 0.5f, baseY + 1.25f + topH * 0.5f, z}, {len, topH, wallT}, p3WallCream, collider);
        } else {
            add(name, room, {(x1 + x2) * 0.5f, baseY + h * 0.5f, z}, {len, h, wallT}, col, collider);
        }
    };

    auto addWallZ = [&](const std::string& name, const std::string& room, float x, float z1, float z2, glm::vec3 col, float h = 3.2f, float baseY = 6.4f, bool collider = true) {
        float len = z2 - z1;
        if (len <= 0.02f) return;
        if (std::abs(baseY - Y3) < 0.05f && h >= 2.8f) {
            const float czH   = 0.08f;
            const float dadoH = 1.25f - czH;
            const float topH  = h - 1.25f;
            add(name + "_Contrazocalo", room, {x, baseY + czH * 0.5f, (z1 + z2) * 0.5f}, {wallT + 0.02f, czH, len}, p3BaseDark, false);
            add(name + "_Zocalo",       room, {x, baseY + czH + dadoH * 0.5f, (z1 + z2) * 0.5f}, {wallT, dadoH, len}, p3DadoBeige, collider);
            add(name,                   room, {x, baseY + 1.25f + topH * 0.5f, (z1 + z2) * 0.5f}, {wallT, topH, len}, p3WallCream, collider);
        } else {
            add(name, room, {x, baseY + h * 0.5f, (z1 + z2) * 0.5f}, {wallT, h, len}, col, collider);
        }
    };

    // Puertas del 3er piso: marco sobresaliendo 0.06m (0.32m prof.), hoja madera 2.15m, travesano y 2 vidrios superiores hasta 2.95m
    auto addDoorOpeningX = [&](const std::string& prefix, const std::string& room, float doorX, float z, glm::vec3 /*col*/, float swingDirZ) {
        float dL = doorX - doorW * 0.5f;
        float dR = doorX + doorW * 0.5f;
        const float leafH   = 2.15f;
        const float frameH  = 2.95f;
        const float frameD  = wallT + 0.12f; // sobresale 0.06m por cada lado de la pared
        const float glassCY = Y3 + 0.5f * (leafH + frameH);
        const float glassH  = frameH - leafH - 0.12f; // 0.68m
        const float glassW  = (doorW - 0.22f) * 0.5f; // 0.59m cada vidrio

        // Marco de madera marron (0.541, 0.424, 0.385 - muestreado de geometry_0)
        add("Marco_Piso3_" + prefix + "_Izq", room, {dL + 0.04f, Y3 + frameH * 0.5f, z}, {0.08f, frameH, frameD}, p3DoorWood, false);
        add("Marco_Piso3_" + prefix + "_Der", room, {dR - 0.04f, Y3 + frameH * 0.5f, z}, {0.08f, frameH, frameD}, p3DoorWood, false);
        add("Marco_Piso3_" + prefix + "_H",   room, {doorX, Y3 + leafH + 0.035f, z},     {doorW, 0.07f, frameD},  p3DoorWood, false);
        add("Marco_Piso3_" + prefix + "_Top", room, {doorX, Y3 + frameH - 0.035f, z},    {doorW, 0.07f, frameD},  p3DoorWood, false);
        // Parante central vertical dividiendo los dos vidrios superiores
        add("Marco_Piso3_" + prefix + "_V",   room, {doorX, glassCY, z},                 {0.06f, glassH + 0.04f, frameD - 0.04f}, p3DoorWood, false);

        // Dos vidrios superiores separados por el parante central hasta 2.95m
        add("Vidrio_Piso3_" + prefix + "_Izq", room, {doorX - 0.325f, glassCY, z}, {glassW, glassH, 0.04f}, p3GlassCol, false);
        add("Vidrio_Piso3_" + prefix + "_Der", room, {doorX + 0.325f, glassCY, z}, {glassW, glassH, 0.04f}, p3GlassCol, false);

        // Franja superior crema sobre el marco (2.95m..3.20m)
        add("Dintel_Piso3_" + prefix, room, {doorX, Y3 + frameH + (wallH - frameH) * 0.5f, z}, {doorW, wallH - frameH, wallT}, p3WallCream, false);

        // Hoja de madera abierta hasta 2.15m con textura puerta_piso3.jpg
        add("Puerta_" + prefix, room,
            {dL + 0.06f, Y3 + leafH * 0.5f, z + swingDirZ * 0.64f},
            {1.24f, leafH, 0.06f},
            (texPuertaPiso3 != 0) ? glm::vec3(1.0f) : p3DoorWood,
            false, false, texPuertaPiso3, {0.0f, 90.0f, 0.0f});
    };

    auto addWallWithDoorX = [&](const std::string& prefix, const std::string& room, float x1, float x2, float z, float doorX, glm::vec3 col, float swingDirZ) {
        float dL = doorX - doorW * 0.5f;
        float dR = doorX + doorW * 0.5f;
        addWallX("Pared_" + prefix + "_Izq", room, x1, dL, z, col);
        addWallX("Pared_" + prefix + "_Der", room, dR, x2, z, col);
        addDoorOpeningX(prefix, room, doorX, z, col, swingDirZ);
    };

    // =========================================================================
    // 3ER PISO (Y = 6.4m): ESCUELA DE INFORMATICA - ACABADO ARQUITECTONICO LIMPIO
    // =========================================================================
    // Losa base y pasillo central con piso_piso3.jpg repetido con GL_REPEAT (1 loseta = 0.5m, tex 2x2 => 1 UV = 1.0m)
    glm::vec3 p3FloorTint = (texPisoPiso3 != 0) ? glm::vec3(0.96f, 0.96f, 0.94f) : p3FloorGray;
    add("Piso_3erPiso_Informatica", "Pasillo_Piso3", {0.0f, Y3 - 0.10f, 0.0f}, {46.0f, 0.20f, 20.0f},
        p3FloorTint, false, false, texPisoPiso3, {0.0f, 0.0f, 0.0f}, {46.0f, 20.0f});
    add("Pasillo_Central_Piso3", "Pasillo_Piso3", {0.0f, Y3 + 0.01f, 0.0f}, {46.0f, 0.02f, 3.20f},
        p3FloorTint, false, false, texPisoPiso3, {0.0f, 0.0f, 0.0f}, {46.0f, 3.2f});

    // Techo cerrado del pasillo central en Y = 9.6f (gris claro/blanco mate 0.85, 0.85, 0.84)
    add("Techo_Pasillo_Piso3", "Pasillo_Piso3", {0.0f, Y3 + 3.20f, 0.0f}, {46.0f, 0.08f, 3.40f}, p3CeilMatte, false);

    // Muro perimetral superior / cornisa gris arquitectonica
    add("Cornisa_Norte_Piso3", "Estructura", {-0.5f, Y3 + wallH + 0.10f, -8.5f}, {45.2f, 0.20f, 0.28f}, p3PorticoCol, false);
    add("Cornisa_Sur_Piso3",   "Estructura", { 0.0f, Y3 + wallH + 0.10f,  8.5f}, {46.2f, 0.20f, 0.28f}, p3PorticoCol, false);
    add("Cornisa_Oeste_N",     "Estructura", {-23.0f, Y3 + wallH + 0.10f, -5.05f}, {0.28f, 0.20f, 7.1f}, p3PorticoCol, false);
    add("Cornisa_Oeste_S",     "Estructura", {-23.0f, Y3 + wallH + 0.10f,  5.05f}, {0.28f, 0.20f, 7.1f}, p3PorticoCol, false);

    // Porticos completos cada 4.5m (dos columnas salientes 0.22m + viga transversal 0.35m) y luminarias emisivas entre vigas
    const float northDoors[6] = {-20.0f, -10.0f, -2.0f, 5.0f, 12.0f, 19.5f};
    const float southDoors[8] = {-20.0f, -10.0f, -5.5f, -2.0f, 5.0f, 11.1f, 14.0f, 19.0f};
    auto adjustColForDoors = [&](float x, const float* doors, int count) -> float {
        for (int k = 0; k < count; ++k) {
            if (std::abs(x - doors[k]) < 0.85f) {
                return (x >= doors[k]) ? (doors[k] + 0.88f) : (doors[k] - 0.88f);
            }
        }
        return x;
    };

    const int numPorticos = 10;
    for (int p = 0; p < numPorticos; ++p) {
        float px = 20.25f - p * 4.5f;
        float cxN = adjustColForDoors(px, northDoors, 6);
        float cxS = adjustColForDoors(px, southDoors, 8);
        // Viga transversal en el techo (0.35m de alto)
        add("Viga_Portico_Piso3_" + std::to_string(p + 1), "Pasillo_Piso3",
            {px, Y3 + 3.20f - 0.175f, 0.0f}, {0.26f, 0.35f, 3.20f}, p3PorticoCol, false);
        // Columnas salientes 0.22m pegadas a los muros Norte y Sur
        add("Columna_Portico_Piso3_N_" + std::to_string(p + 1), "Pasillo_Piso3",
            {cxN, Y3 + 1.60f, -1.39f}, {0.26f, 3.20f, 0.22f}, p3PorticoCol, false);
        add("Columna_Portico_Piso3_S_" + std::to_string(p + 1), "Pasillo_Piso3",
            {cxS, Y3 + 1.60f,  1.39f}, {0.26f, 3.20f, 0.22f}, p3PorticoCol, false);

        // Luminaria rectangular blanca emisiva centrada entre cada par de vigas
        if (p + 1 < numPorticos) {
            float lx = px - 2.25f;
            add("Carcasa_Luminaria_Piso3_" + std::to_string(p + 1), "Pasillo_Piso3",
                {lx, Y3 + 3.15f, 0.0f}, {1.42f, 0.03f, 0.40f}, p3PorticoCol, false);
            add("Luminaria_Piso3_" + std::to_string(p + 1), "Pasillo_Piso3",
                {lx, Y3 + 3.12f, 0.0f}, {1.34f, 0.04f, 0.32f}, {0.98f, 0.99f, 1.00f}, false);
        }
    }

    // =========================================================================
    // MAMPARA DE VIDRIO (UNICA ENTRADA Y SALIDA DEL 3ER PISO, X = 22.15)
    // Marcos de aluminio/madera + vidrios semitransparentes + doble puerta abatible abierta + senaletica SALIDA
    // =========================================================================
    const float xMam = 22.15f;
    for (float sgn : {-1.0f, 1.0f}) {
        std::string suf = (sgn > 0.0f) ? "Sur" : "Norte";
        float zMid = sgn * 1.28f;
        // Marcos fijos laterales de aluminio y zocalo inferior de madera (colisionables en los panos fijos)
        add("Mampara_Marco_" + suf + "_Ext", "Mampara_Vidrio_Salida", {xMam, Y3 + 1.58f, sgn * 1.57f}, {0.09f, 3.16f, 0.07f}, p3AlumGray, true);
        add("Mampara_Marco_" + suf + "_Int", "Mampara_Vidrio_Salida", {xMam, Y3 + 1.58f, sgn * 0.96f}, {0.09f, 3.16f, 0.07f}, p3AlumGray, true);
        add("Mampara_Marco_" + suf + "_Mid", "Mampara_Vidrio_Salida", {xMam, Y3 + 1.05f, zMid},        {0.08f, 0.07f, 0.62f}, p3AlumGray, false);
        add("Mampara_Marco_" + suf + "_Bot", "Mampara_Vidrio_Salida", {xMam, Y3 + 0.06f, zMid},        {0.09f, 0.12f, 0.62f}, p3DoorWood, true);
        // Panos laterales de vidrio semitransparentes
        add("Mampara_Vidrio_" + suf + "_Low", "Mampara_Vidrio_Salida", {xMam, Y3 + 0.58f, zMid}, {0.028f, 0.90f, 0.56f}, p3GlassCol, true, false, 0, {0,0,0}, {1,1}, 0.36f);
        add("Mampara_Vidrio_" + suf + "_Up",  "Mampara_Vidrio_Salida", {xMam, Y3 + 1.72f, zMid}, {0.028f, 1.26f, 0.56f}, p3GlassCol, false, false, 0, {0,0,0}, {1,1}, 0.36f);
    }
    // Travesano, cabezal y vidrio superior de la mampara (sobre los 2.38m, paso libre debajo)
    add("Mampara_Marco_Travesano", "Mampara_Vidrio_Salida", {xMam, Y3 + 2.38f, 0.0f}, {0.09f, 0.09f, 3.20f}, p3AlumGray, false);
    add("Mampara_Marco_Cabezal",   "Mampara_Vidrio_Salida", {xMam, Y3 + 3.14f, 0.0f}, {0.09f, 0.09f, 3.20f}, p3AlumGray, false);
    add("Mampara_Vidrio_Superior", "Mampara_Vidrio_Salida", {xMam, Y3 + 2.76f, 0.0f}, {0.028f, 0.68f, 3.06f}, p3GlassCol, false, false, 0, {0,0,0}, {1,1}, 0.34f);

    // Doble hoja abatible de vidrio abiertas hacia el pasillo (Z = +-0.92, dejando paso central libre de 1.76m)
    for (float sgn : {-1.0f, 1.0f}) {
        std::string suf = (sgn > 0.0f) ? "Sur" : "Norte";
        float zLeaf = sgn * 0.92f;
        float xLeaf = xMam - 0.46f;
        add("Mampara_Puerta_" + suf + "_MarcoTop", "Mampara_Vidrio_Salida", {xLeaf, Y3 + 2.30f, zLeaf}, {0.88f, 0.06f, 0.055f}, p3AlumGray, false);
        add("Mampara_Puerta_" + suf + "_MarcoBot", "Mampara_Vidrio_Salida", {xLeaf, Y3 + 0.08f, zLeaf}, {0.88f, 0.14f, 0.055f}, p3AlumGray, false);
        add("Mampara_Puerta_" + suf + "_MarcoBis", "Mampara_Vidrio_Salida", {xMam - 0.04f, Y3 + 1.19f, zLeaf}, {0.06f, 2.28f, 0.055f}, p3AlumGray, false);
        add("Mampara_Puerta_" + suf + "_MarcoExt", "Mampara_Vidrio_Salida", {xMam - 0.88f, Y3 + 1.19f, zLeaf}, {0.06f, 2.28f, 0.055f}, p3AlumGray, false);
        add("Mampara_Puerta_" + suf + "_Vidrio",   "Mampara_Vidrio_Salida", {xLeaf, Y3 + 1.21f, zLeaf}, {0.78f, 2.08f, 0.022f}, p3GlassCol, false, false, 0, {0,0,0}, {1,1}, 0.36f);
        add("Manija_Mampara_" + suf,               "Mampara_Vidrio_Salida", {xMam - 0.78f, Y3 + 1.05f, zLeaf - sgn * 0.05f}, {0.04f, 0.42f, 0.05f}, {0.86f, 0.88f, 0.90f}, false);
    }

    // Senaletica verde "SALIDA" iluminada encima de la Mampara de Vidrio (visible desde todo el pasillo)
    {
        float xSign = xMam - 0.09f;
        float ySign = Y3 + 2.64f;
        glm::vec3 signGreen{0.08f, 0.76f, 0.28f};
        glm::vec3 signWhite{0.97f, 0.98f, 0.98f};
        add("Senal_Salida_Mampara_Marco", "Mampara_Vidrio_Salida", {xSign + 0.01f, ySign, 0.0f}, {0.06f, 0.42f, 1.38f}, p3AlumGray, false);
        add("Senal_Salida_Mampara_Fondo", "Mampara_Vidrio_Salida", {xSign, ySign, 0.0f},         {0.06f, 0.36f, 1.30f}, signGreen, false);
        // Letras geometricas blancas "S A L I D A" orientadas hacia -X (pasillo)
        float xTxt = xSign - 0.036f;
        float yTop = ySign + 0.09f, yMid = ySign, yBot = ySign - 0.09f;
        // S (z = -0.45)
        add("Senal_Salida_Let_S1", "Mampara_Vidrio_Salida", {xTxt, yTop, -0.45f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
        add("Senal_Salida_Let_S2", "Mampara_Vidrio_Salida", {xTxt, yMid, -0.45f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
        add("Senal_Salida_Let_S3", "Mampara_Vidrio_Salida", {xTxt, yBot, -0.45f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
        // A (z = -0.27)
        add("Senal_Salida_Let_A1", "Mampara_Vidrio_Salida", {xTxt, ySign, -0.31f}, {0.012f, 0.21f, 0.03f}, signWhite, false);
        add("Senal_Salida_Let_A2", "Mampara_Vidrio_Salida", {xTxt, ySign, -0.23f}, {0.012f, 0.21f, 0.03f}, signWhite, false);
        add("Senal_Salida_Let_A3", "Mampara_Vidrio_Salida", {xTxt, yTop,  -0.27f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
        add("Senal_Salida_Let_A4", "Mampara_Vidrio_Salida", {xTxt, yMid,  -0.27f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
        // L (z = -0.09)
        add("Senal_Salida_Let_L1", "Mampara_Vidrio_Salida", {xTxt, ySign, -0.13f}, {0.012f, 0.21f, 0.03f}, signWhite, false);
        add("Senal_Salida_Let_L2", "Mampara_Vidrio_Salida", {xTxt, yBot,  -0.09f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
        // I (z = +0.06)
        add("Senal_Salida_Let_I1", "Mampara_Vidrio_Salida", {xTxt, ySign,  0.06f}, {0.012f, 0.21f, 0.03f}, signWhite, false);
        // D (z = +0.22)
        add("Senal_Salida_Let_D1", "Mampara_Vidrio_Salida", {xTxt, ySign,  0.18f}, {0.012f, 0.21f, 0.03f}, signWhite, false);
        add("Senal_Salida_Let_D2", "Mampara_Vidrio_Salida", {xTxt, ySign,  0.26f}, {0.012f, 0.17f, 0.03f}, signWhite, false);
        add("Senal_Salida_Let_D3", "Mampara_Vidrio_Salida", {xTxt, yTop,   0.22f}, {0.012f, 0.03f, 0.10f}, signWhite, false);
        add("Senal_Salida_Let_D4", "Mampara_Vidrio_Salida", {xTxt, yBot,   0.22f}, {0.012f, 0.03f, 0.10f}, signWhite, false);
        // A (z = +0.42)
        add("Senal_Salida_Let_A5", "Mampara_Vidrio_Salida", {xTxt, ySign,  0.38f}, {0.012f, 0.21f, 0.03f}, signWhite, false);
        add("Senal_Salida_Let_A6", "Mampara_Vidrio_Salida", {xTxt, ySign,  0.46f}, {0.012f, 0.21f, 0.03f}, signWhite, false);
        add("Senal_Salida_Let_A7", "Mampara_Vidrio_Salida", {xTxt, yTop,   0.42f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
        add("Senal_Salida_Let_A8", "Mampara_Vidrio_Salida", {xTxt, yMid,   0.42f}, {0.012f, 0.03f, 0.11f}, signWhite, false);
    }

    // Pizarra de horarios real (pizarra_horarios_piso3.jpg) a la derecha del ingreso (pared Norte Z = -1.48)
    add("Marco_Pizarra_Horarios_P3", "Pasillo_Piso3", {14.2f, Y3 + 1.72f, -1.48f}, {2.24f, 1.48f, 0.04f}, p3AlumGray, false);
    add("Pizarra_Horarios_Piso3",    "Pasillo_Piso3", {14.2f, Y3 + 1.72f, -1.45f}, {2.12f, 1.38f, 0.03f},
        (texPizarraHorariosPiso3 != 0) ? glm::vec3(1.0f) : glm::vec3(0.95f), false, false, texPizarraHorariosPiso3);

    // Cartel "AFORO 674 PERSONAS" y 4 placas negras/azules de promociones (0.02m espesor + 4 pernos blancos)
    auto addPanelConPernos = [&](const std::string& pname, float px, float py, float pzWall, float normalZ,
                                 float pw, float ph, unsigned int texId, glm::vec3 fallbackCol) {
        glm::vec3 rot = (normalZ < 0.0f) ? glm::vec3(0.0f, 180.0f, 0.0f) : glm::vec3(0.0f);
        float zPanel = pzWall + normalZ * 0.015f;
        float zBolt  = pzWall + normalZ * 0.024f;
        add(pname, "Pasillo_Piso3", {px, py, zPanel}, {pw, ph, 0.02f},
            (texId != 0) ? glm::vec3(1.0f) : fallbackCol, false, false, texId, rot);
        float bxOff = pw * 0.5f - 0.045f;
        float byOff = ph * 0.5f - 0.045f;
        glm::vec3 boltCol{0.96f, 0.97f, 0.98f};
        add("Perno_" + pname + "_TL", "Pasillo_Piso3", {px - bxOff, py + byOff, zBolt}, {0.026f, 0.026f, 0.024f}, boltCol, false);
        add("Perno_" + pname + "_TR", "Pasillo_Piso3", {px + bxOff, py + byOff, zBolt}, {0.026f, 0.026f, 0.024f}, boltCol, false);
        add("Perno_" + pname + "_BL", "Pasillo_Piso3", {px - bxOff, py - byOff, zBolt}, {0.026f, 0.026f, 0.024f}, boltCol, false);
        add("Perno_" + pname + "_BR", "Pasillo_Piso3", {px + bxOff, py - byOff, zBolt}, {0.026f, 0.026f, 0.024f}, boltCol, false);
    };
    // Cartel AFORO 674 PERSONAS al ingreso (pared Sur)
    addPanelConPernos("Cartel_Aforo_674_Piso3", 21.15f, Y3 + 1.85f,  1.49f, -1.0f, 0.56f, 0.42f, texCartelAforoPiso3, {0.95f, 0.96f, 0.98f});
    // 4 placas de promociones (2 lado Sur, 2 lado Norte)
    addPanelConPernos("Placa_Promo_Piso3_1", 17.45f, Y3 + 1.72f,  1.49f, -1.0f, 0.58f, 0.74f, texPlacaPromo[0], {0.08f, 0.14f, 0.26f});
    addPanelConPernos("Placa_Promo_Piso3_2", 16.55f, Y3 + 1.72f,  1.49f, -1.0f, 0.58f, 0.74f, texPlacaPromo[1], {0.10f, 0.11f, 0.15f});
    addPanelConPernos("Placa_Promo_Piso3_3",  8.75f, Y3 + 1.72f, -1.49f,  1.0f, 0.58f, 0.74f, texPlacaPromo[2], {0.07f, 0.16f, 0.30f});
    addPanelConPernos("Placa_Promo_Piso3_4",  7.85f, Y3 + 1.72f, -1.49f,  1.0f, 0.58f, 0.74f, texPlacaPromo[3], {0.10f, 0.12f, 0.18f});

    // 3 Bancas de madera (0.65, 0.35, 0.18) con asiento, 4 patas y travesano inferior pegadas a la pared
    auto addBancaP3 = [&](const std::string& id, float bx, float bz) {
        add("Banca_Piso3_" + id + "_Asiento", "Pasillo_Piso3", {bx, Y3 + 0.44f, bz}, {1.36f, 0.06f, 0.38f}, p3BenchWood, false);
        for (float sx : {-0.58f, 0.58f}) {
            for (float sz : {-0.13f, 0.13f}) {
                std::string ptag = std::string(sx < 0 ? "I" : "D") + (sz < 0 ? "N" : "S");
                add("Banca_Piso3_" + id + "_Pata_" + ptag, "Pasillo_Piso3", {bx + sx, Y3 + 0.21f, bz + sz}, {0.06f, 0.42f, 0.06f}, p3BenchWood, false);
            }
            add("Banca_Piso3_" + id + "_TravLat_" + (sx < 0 ? "I" : "D"), "Pasillo_Piso3", {bx + sx, Y3 + 0.14f, bz}, {0.05f, 0.05f, 0.28f}, p3BenchWood, false);
        }
        add("Banca_Piso3_" + id + "_TravInf", "Pasillo_Piso3", {bx, Y3 + 0.14f, bz}, {1.16f, 0.05f, 0.05f}, p3BenchWood, false);
    };
    addBancaP3("1", 17.0f,  1.28f);
    addBancaP3("2",  0.8f, -1.28f);
    addBancaP3("3", -15.0f, 1.28f);

    // 3 Macetas conicas (0.62, 0.52, 0.25) con hojas verdes en abanico
    auto addMacetaConicaP3 = [&](const std::string& id, float mx, float mz) {
        add("Maceta_Piso3_" + id + "_Base",  "Pasillo_Piso3", {mx, Y3 + 0.08f, mz}, {0.22f, 0.16f, 0.22f}, p3PotCol * 0.90f, false);
        add("Maceta_Piso3_" + id + "_Medio", "Pasillo_Piso3", {mx, Y3 + 0.23f, mz}, {0.30f, 0.15f, 0.30f}, p3PotCol, false);
        add("Maceta_Piso3_" + id + "_Borde", "Pasillo_Piso3", {mx, Y3 + 0.37f, mz}, {0.38f, 0.13f, 0.38f}, p3PotCol * 1.05f, false);
        add("Maceta_Piso3_" + id + "_Tierra","Pasillo_Piso3", {mx, Y3 + 0.43f, mz}, {0.32f, 0.03f, 0.32f}, {0.24f, 0.18f, 0.12f}, false);
        // 7 hojas verdes en abanico
        const float anglesY[7] = {0.0f, 52.0f, 104.0f, 156.0f, 208.0f, 260.0f, 312.0f};
        for (int f = 0; f < 7; ++f) {
            float rad = glm::radians(anglesY[f]);
            float dx = std::sin(rad) * 0.11f;
            float dz = std::cos(rad) * 0.11f;
            glm::vec3 leafCol = (f % 2 == 0) ? glm::vec3(0.17f, 0.46f, 0.19f) : glm::vec3(0.24f, 0.56f, 0.24f);
            add("Planta_Piso3_" + id + "_H" + std::to_string(f + 1), "Pasillo_Piso3",
                {mx + dx, Y3 + 0.62f + (f % 2) * 0.07f, mz + dz},
                {0.10f, 0.46f, 0.025f}, leafCol, false, false, 0,
                {32.0f * std::cos(rad), anglesY[f], -32.0f * std::sin(rad)});
        }
    };
    addMacetaConicaP3("1", 17.5f, -1.24f);
    addMacetaConicaP3("2", 12.6f,  1.24f);
    addMacetaConicaP3("3", -7.8f, -1.24f);

    // Tacho naranja al inicio del pasillo (junto al ingreso de Escalera 01)
    add("Tacho_Naranja_Piso3",      "Pasillo_Piso3", {21.35f, Y3 + 0.34f, -1.24f}, {0.38f, 0.68f, 0.36f}, {0.90f, 0.42f, 0.10f}, false);
    add("Tacho_Naranja_Piso3_Tapa", "Pasillo_Piso3", {21.35f, Y3 + 0.72f, -1.24f}, {0.42f, 0.10f, 0.40f}, {0.76f, 0.32f, 0.07f}, false);

    // Gabinete rojo contra incendios en el pasillo del 3er piso
    add("Gabinete_Incendio_Piso3",        "Pasillo_Piso3", {8.6f, Y3 + 1.38f, 1.42f}, {0.68f, 0.84f, 0.20f}, {0.82f, 0.12f, 0.12f}, false);
    add("Vidrio_Gabinete_Incendio_Piso3", "Pasillo_Piso3", {8.6f, Y3 + 1.38f, 1.31f}, {0.52f, 0.66f, 0.03f}, p3GlassCol, false);

    // Senales verdes "S" de zona segura sismica en el pasillo
    auto addSenalSP3 = [&](const std::string& id, float sx, float sz, float normalZ) {
        float zFront = sz + normalZ * 0.025f;
        add("Senal_S_Piso3_" + id + "_Fondo", "Pasillo_Piso3", {sx, Y3 + 2.30f, sz}, {0.26f, 0.34f, 0.03f}, exitGreen, false);
        add("Senal_S_Piso3_" + id + "_Top",   "Pasillo_Piso3", {sx, Y3 + 2.38f, zFront}, {0.13f, 0.035f, 0.015f}, {0.96f, 0.97f, 0.97f}, false);
        add("Senal_S_Piso3_" + id + "_Mid",   "Pasillo_Piso3", {sx, Y3 + 2.30f, zFront}, {0.13f, 0.035f, 0.015f}, {0.96f, 0.97f, 0.97f}, false);
        add("Senal_S_Piso3_" + id + "_Bot",   "Pasillo_Piso3", {sx, Y3 + 2.22f, zFront}, {0.13f, 0.035f, 0.015f}, {0.96f, 0.97f, 0.97f}, false);
    };
    addSenalSP3("1", 16.25f, -1.48f,  1.0f);
    addSenalSP3("2",  0.20f, -1.48f,  1.0f);
    addSenalSP3("3", -16.8f,  1.48f, -1.0f);

    // =========================================================================
    // CIERRE DEL EXTREMO OESTE DEL PASILLO (X = -22.90): PARED + VENTANA FIJA CERRADA (SIN SALIDA)
    // Con colision AABB completa para dejar claro que la unica salida es la Mampara de Vidrio al Este
    // =========================================================================
    const float xCierreOeste = -22.90f;
    // Muro inferior solido (0..1.25m) con contrazocalo, pilares laterales y dintel superior (todos con colision AABB)
    add("Pared_CierreOeste_Contrazocalo", "Pasillo_Piso3", {xCierreOeste + 0.02f, Y3 + 0.04f, 0.0f},  {wallT + 0.02f, 0.08f, 3.20f}, p3BaseDark, false);
    add("Pared_CierreOeste_Antepecho",    "Pasillo_Piso3", {xCierreOeste, Y3 + 0.665f, 0.0f},         {wallT, 1.17f, 3.20f}, p3DadoBeige, true);
    add("Pared_CierreOeste_PilarNorte",   "Pasillo_Piso3", {xCierreOeste, Y3 + 2.225f, -1.375f},      {wallT, 1.95f, 0.45f}, p3WallCream, true);
    add("Pared_CierreOeste_PilarSur",     "Pasillo_Piso3", {xCierreOeste, Y3 + 2.225f,  1.375f},      {wallT, 1.95f, 0.45f}, p3WallCream, true);
    add("Pared_CierreOeste_Dintel",       "Pasillo_Piso3", {xCierreOeste, Y3 + 2.875f,  0.0f},        {wallT, 0.65f, 2.30f}, p3WallCream, true);
    // Ventana fija cerrada de aluminio + vidrio semitransparente con colision AABB en el vano central
    add("Ventana_Oeste_Alfeizar",     "Pasillo_Piso3", {xCierreOeste, Y3 + 1.27f,  0.0f},  {wallT + 0.06f, 0.06f, 2.34f}, p3AlumGray, true);
    add("Ventana_Oeste_MarcoTop",     "Pasillo_Piso3", {xCierreOeste, Y3 + 2.53f,  0.0f},  {0.08f, 0.06f, 2.30f}, p3AlumGray, false);
    add("Ventana_Oeste_MarcoNorte",   "Pasillo_Piso3", {xCierreOeste, Y3 + 1.90f, -1.13f}, {0.08f, 1.24f, 0.06f}, p3AlumGray, true);
    add("Ventana_Oeste_MarcoSur",     "Pasillo_Piso3", {xCierreOeste, Y3 + 1.90f,  1.13f}, {0.08f, 1.24f, 0.06f}, p3AlumGray, true);
    add("Ventana_Oeste_ParanteCentro","Pasillo_Piso3", {xCierreOeste, Y3 + 1.90f,  0.0f},  {0.07f, 1.24f, 0.06f}, p3AlumGray, true);
    add("Ventana_Oeste_Vidrio_Norte", "Pasillo_Piso3", {xCierreOeste, Y3 + 1.90f, -0.56f}, {0.03f, 1.20f, 1.08f}, p3GlassCol, true, false, 0, {0,0,0}, {1,1}, 0.38f);
    add("Ventana_Oeste_Vidrio_Sur",   "Pasillo_Piso3", {xCierreOeste, Y3 + 1.90f,  0.56f}, {0.03f, 1.20f, 1.08f}, p3GlassCol, true, false, 0, {0,0,0}, {1,1}, 0.38f);

    // Columnas estructurales que sostienen el 3er piso desde Y = 0.0 hasta Y = 6.2
    float colX[7] = {-23.0f, -14.0f, -5.0f, 3.0f, 11.0f, 18.0f, 22.8f};
    for (int i = 0; i < 7; ++i) {
        add("Columna_Norte_" + std::to_string(i + 1), "Estructura", {colX[i], 3.1f, -8.4f}, {0.45f, 6.2f, 0.45f}, elevGray, false);
        add("Columna_Sur_" + std::to_string(i + 1),   "Estructura", {colX[i], 3.1f,  8.4f}, {0.45f, 6.2f, 0.45f}, elevGray, false);
    }

    // =========================================================================
    // ALA NORTE - 3ER PISO (Z: -1.6 a -8.5, de izquierda a derecha)
    // =========================================================================

    // 1. Laboratorio_Computo_Oeste (X: -23 a -14) - Puerta en X = -20.0
    addWallZ("Pared_LabOeste_Oeste", "Laboratorio_Computo_Oeste", -23.0f, -8.5f, -1.6f, wallGray);
    addWallX("Pared_LabOeste_Norte", "Laboratorio_Computo_Oeste", -23.0f, -14.0f, -8.5f, panelBlue);
    addWallZ("Pared_LabOeste_Este",  "Laboratorio_Computo_Oeste", -14.0f, -8.5f, -1.6f, wallGray);
    addWallWithDoorX("LabOeste_Pasillo", "Laboratorio_Computo_Oeste", -23.0f, -14.0f, -1.6f, -20.0f, wallGray, -1.0f);
    for (int r = 0; r < 3; ++r) {
        float z = -3.4f - r * 1.8f;
        add("MesaPC_LabOeste_" + std::to_string(r + 1), "Laboratorio_Computo_Oeste",
            {-16.5f, Y3 + 0.42f, z}, {4.2f, 0.84f, 0.85f}, pcDeskCol);
        for (int m = 0; m < 3; ++m) {
            float mx = -18.0f + m * 1.5f;
            add("Monitor_LabOeste_" + std::to_string(r + 1) + "_" + std::to_string(m + 1),
                "Laboratorio_Computo_Oeste", {mx, Y3 + 1.02f, z - 0.15f}, {0.42f, 0.34f, 0.10f}, monitorCol, false);
        }
    }
    add("MesaPC_LabOeste_Lateral", "Laboratorio_Computo_Oeste", {-22.1f, Y3 + 0.42f, -5.8f}, {0.85f, 0.84f, 3.8f}, pcDeskCol);

    // 2. Aula_1 (X: -14 a -5) - Puerta en X = -10.0, 5 filas de carpetas/bancas
    addWallX("Pared_Aula1_Norte", "Aula_1", -14.0f, -5.0f, -8.5f, panelBlue);
    addWallZ("Pared_Aula1_Este",  "Aula_1", -5.0f, -8.5f, -1.6f, wallGray);
    addWallWithDoorX("Aula1_Pasillo", "Aula_1", -14.0f, -5.0f, -1.6f, -10.0f, wallGray, -1.0f);
    add("Pizarra_Aula1", "Aula_1", {-9.5f, Y3 + 1.65f, -8.35f}, {4.2f, 1.2f, 0.08f}, boardGreen, false);
    for (int f = 0; f < 5; ++f) {
        float z = -3.0f - f * 1.05f;
        add("Carpeta_Aula1_Izq_" + std::to_string(f + 1), "Aula_1", {-12.2f, Y3 + 0.40f, z}, {2.4f, 0.78f, 0.52f}, deskWood);
        add("Carpeta_Aula1_Der_" + std::to_string(f + 1), "Aula_1", {-7.2f,  Y3 + 0.40f, z}, {3.2f, 0.78f, 0.52f}, deskWood);
    }

    // 3. Aula_3 (X: -5 a +3) - Puerta en X = -2.0, 5 filas de carpetas/bancas
    addWallX("Pared_Aula3_Norte", "Aula_3", -5.0f, 3.0f, -8.5f, panelBlue);
    addWallZ("Pared_Aula3_Este",  "Aula_3", 3.0f, -8.5f, -1.6f, wallGray);
    addWallWithDoorX("Aula3_Pasillo", "Aula_3", -5.0f, 3.0f, -1.6f, -2.0f, wallGray, -1.0f);
    add("Pizarra_Aula3", "Aula_3", {-1.0f, Y3 + 1.65f, -8.35f}, {3.8f, 1.2f, 0.08f}, boardGreen, false);
    for (int f = 0; f < 5; ++f) {
        float z = -3.0f - f * 1.05f;
        add("Carpeta_Aula3_Izq_" + std::to_string(f + 1), "Aula_3", {-3.8f, Y3 + 0.40f, z}, {1.6f, 0.78f, 0.52f}, deskWood);
        add("Carpeta_Aula3_Der_" + std::to_string(f + 1), "Aula_3", {0.6f,  Y3 + 0.40f, z}, {3.2f, 0.78f, 0.52f}, deskWood);
    }

    // 4. Aula_2 (X: +3 a +11) - Puerta en X = +5.0, 5 filas de carpetas/bancas
    addWallX("Pared_Aula2_Norte", "Aula_2", 3.0f, 11.0f, -8.5f, panelBlue);
    addWallZ("Pared_Aula2_Este",  "Aula_2", 11.0f, -8.5f, -1.6f, wallGray);
    addWallWithDoorX("Aula2_Pasillo", "Aula_2", 3.0f, 11.0f, -1.6f, 5.0f, wallGray, -1.0f);
    add("Pizarra_Aula2", "Aula_2", {7.0f, Y3 + 1.65f, -8.35f}, {3.8f, 1.2f, 0.08f}, boardGreen, false);
    for (int f = 0; f < 5; ++f) {
        float z = -3.0f - f * 1.05f;
        add("Carpeta_Aula2_Izq_" + std::to_string(f + 1), "Aula_2", {3.65f, Y3 + 0.40f, z}, {0.9f, 0.78f, 0.52f}, deskWood);
        add("Carpeta_Aula2_Der_" + std::to_string(f + 1), "Aula_2", {8.2f,  Y3 + 0.40f, z}, {4.0f, 0.78f, 0.52f}, deskWood);
    }

    // 5. Direccion_Informatica y Pasaje_322 (X: +11 a +18) - Entrada Pasaje 322 en X = +12.0
    addWallX("Pared_Direccion_Norte", "Direccion_Informatica", 11.0f, 18.0f, -8.5f, panelBlue);
    addWallZ("Pared_Direccion_Este",  "Direccion_Informatica", 18.0f, -8.5f, -1.6f, wallGray);
    addWallWithDoorX("Pasaje322_Pasillo", "Pasaje_322", 11.0f, 18.0f, -1.6f, 12.0f, wallGray, -1.0f);
    addWallZ("Tabique_Pasaje322_Este", "Pasaje_322", 13.2f, -4.2f, -1.6f, partWall);
    addWallX("Tabique_Direccion_Sur",  "Direccion_Informatica", 13.2f, 18.0f, -4.2f, partWall);
    addWallZ("Tabique_Ascensor_Deposito", "Pasaje_322", 15.8f, -4.2f, -1.6f, partWall);
    add("Modulo_Ascensor", "Pasaje_322", {14.5f, Y3 + 1.55f, -2.9f}, {2.2f, 3.1f, 2.2f}, elevGray);
    add("Puerta_Ascensor", "Pasaje_322", {13.35f, Y3 + 1.15f, -2.9f}, {0.10f, 2.2f, 1.2f}, {0.28f, 0.32f, 0.36f}, false);
    add("Estante_Deposito", "Pasaje_322", {16.9f, Y3 + 0.9f, -2.9f}, {1.6f, 1.8f, 1.6f}, deskWood);
    add("Escritorio_Direccion", "Direccion_Informatica", {16.0f, Y3 + 0.42f, -6.6f}, {2.4f, 0.84f, 1.1f}, deskWood);
    add("Mesa_Reunion_Direccion", "Direccion_Informatica", {12.4f, Y3 + 0.42f, -7.2f}, {1.6f, 0.84f, 1.0f}, deskWood);

    // 6. Secretaria_Direccion (X: +18 a +22) - Puerta en X = +19.5
    addWallX("Pared_SecDir_Norte", "Secretaria_Direccion", 18.0f, 22.0f, -8.5f, panelBlue);
    addWallZ("Pared_SecDir_Este",  "Secretaria_Direccion", 22.0f, -8.5f, -1.6f, wallGray);
    addWallWithDoorX("SecDir_Pasillo", "Secretaria_Direccion", 18.0f, 22.0f, -1.6f, 19.5f, wallGray, -1.0f);
    add("Mostrador_SecDir", "Secretaria_Direccion", {20.4f, Y3 + 0.48f, -5.2f}, {2.2f, 0.96f, 0.9f}, deskWood);
    add("Archivador_SecDir", "Secretaria_Direccion", {21.2f, Y3 + 0.95f, -7.8f}, {1.0f, 1.9f, 0.6f}, elevGray);

    // =========================================================================
    // ALA SUR - 3ER PISO (Z: +1.6 a +8.5, de izquierda a derecha)
    // =========================================================================

    // 1. Cubiculos_308_312 (X: -23 a -8) con tabiques divisores y pasaje 323
    addWallZ("Pared_Cubiculos_Oeste", "Cubiculos_308_312", -23.0f, 1.6f, 8.5f, wallGray);
    addWallX("Pared_Cubiculos_Sur",   "Cubiculos_308_312", -23.0f, -8.0f, 8.5f, panelBlue);
    addWallZ("Pared_Cubiculos_Este",  "Cubiculos_308_312", -8.0f, 1.6f, 8.5f, wallGray);
    addWallX("Pared_Cubiculos_Pasillo_1", "Cubiculos_308_312", -23.0f, -20.7f, 1.6f, wallGray);
    addDoorOpeningX("Cubiculos_308", "Cubiculos_308_312", -20.0f, 1.6f, wallGray, 1.0f);
    addWallX("Pared_Cubiculos_Pasillo_2", "Cubiculos_308_312", -19.3f, -10.7f, 1.6f, wallGray);
    addDoorOpeningX("Pasaje_323", "Cubiculos_308_312", -10.0f, 1.6f, wallGray, 1.0f);
    addWallX("Pared_Cubiculos_Pasillo_3", "Cubiculos_308_312", -9.3f, -8.0f, 1.6f, wallGray);
    float cubDivX[4] = {-20.0f, -17.0f, -14.0f, -11.0f};
    for (int c = 0; c < 4; ++c) {
        addWallZ("Tabique_Cubiculo_" + std::to_string(308 + c), "Cubiculos_308_312", cubDivX[c], 4.8f, 8.5f, partWall, 2.6f);
    }
    for (int c = 0; c < 5; ++c) {
        float cx = -21.5f + c * 3.0f;
        addWallX("Frente_Cubiculo_" + std::to_string(308 + c), "Cubiculos_308_312", cx - 1.4f, cx + 0.1f, 4.8f, partWall, 2.6f);
        add("Escritorio_Cubiculo_" + std::to_string(308 + c), "Cubiculos_308_312", {cx, Y3 + 0.42f, 7.2f}, {1.6f, 0.84f, 0.8f}, deskWood);
    }

    // 2. Oficina_Lab_Computo (X: -8 a -3) - Puerta en X = -5.5
    addWallX("Pared_OfiLab_Sur",  "Oficina_Lab_Computo", -8.0f, -3.0f, 8.5f, panelBlue);
    addWallZ("Pared_OfiLab_Este", "Oficina_Lab_Computo", -3.0f, 1.6f, 8.5f, wallGray);
    addWallWithDoorX("OfiLab_Pasillo", "Oficina_Lab_Computo", -8.0f, -3.0f, 1.6f, -5.5f, wallGray, 1.0f);
    add("Escritorio_OfiLab", "Oficina_Lab_Computo", {-5.5f, Y3 + 0.42f, 5.8f}, {2.2f, 0.84f, 1.0f}, deskWood);
    add("Estante_OfiLab",    "Oficina_Lab_Computo", {-7.4f, Y3 + 0.90f, 7.4f}, {0.7f, 1.80f, 1.4f}, elevGray);

    // 3. Laboratorio_A_314 (X: -3 a +7) con 2 bloques largos de computadoras
    addWallX("Pared_LabA_Sur",  "Laboratorio_A_314", -3.0f, 7.0f, 8.5f, panelBlue);
    addWallZ("Pared_LabA_Este", "Laboratorio_A_314", 7.0f, 1.6f, 8.5f, wallGray);
    addWallX("Pared_LabA_Pasillo_1", "Laboratorio_A_314", -3.0f, -2.7f, 1.6f, wallGray);
    addDoorOpeningX("LabA_Oeste", "Laboratorio_A_314", -2.0f, 1.6f, wallGray, 1.0f);
    addWallX("Pared_LabA_Pasillo_2", "Laboratorio_A_314", -1.3f, 4.3f, 1.6f, wallGray);
    addDoorOpeningX("LabA_Este", "Laboratorio_A_314", 5.0f, 1.6f, wallGray, 1.0f);
    addWallX("Pared_LabA_Pasillo_3", "Laboratorio_A_314", 5.7f, 7.0f, 1.6f, wallGray);
    float labABlockZ[2] = {4.2f, 6.6f};
    for (int b = 0; b < 2; ++b) {
        add("BloquePC_LabA_" + std::to_string(b + 1), "Laboratorio_A_314",
            {1.5f, Y3 + 0.42f, labABlockZ[b]}, {5.2f, 0.84f, 1.1f}, pcDeskCol);
        for (int m = 0; m < 4; ++m) {
            float mx = -0.45f + m * 1.3f;
            add("Monitor_LabA_" + std::to_string(b + 1) + "_" + std::to_string(m + 1),
                "Laboratorio_A_314", {mx, Y3 + 1.02f, labABlockZ[b]}, {0.42f, 0.34f, 0.12f}, monitorCol, false);
        }
    }

    // 4. Sala_Profesores_315 (X: +7 a +12) - Puerta en X = +11.1
    // Letrero guinda DEPARTAMENTO DE INFORMATICA, mesa larga, sillones oscuros y dispensador de agua
    addWallX("Pared_SalaProf_Sur",  "Sala_Profesores_315", 7.0f, 12.0f, 8.5f, panelBlue);
    addWallZ("Pared_SalaProf_Este", "Sala_Profesores_315", 12.0f, 1.6f, 8.5f, wallGray);
    addWallWithDoorX("SalaProf_Pasillo", "Sala_Profesores_315", 7.0f, 12.0f, 1.6f, 11.1f, wallGray, 1.0f);

    // Ventana amplia al fondo Sur de Sala de Profesores
    add("Vidrio_Ventana_SalaProf", "Sala_Profesores_315", {9.5f, Y3 + 1.85f, 8.36f}, {2.6f, 1.85f, 0.05f}, p3GlassCol, false);

    // Letrero guinda "DEPARTAMENTO DE INFORMATICA" en pared interior Este (izquierda al ingresar)
    add("Marco_Letrero_Dpto_Prof", "Sala_Profesores_315", {11.88f, Y3 + 1.82f, 3.65f}, {1.88f, 1.24f, 0.04f}, p3DoorWood, false, false, 0, {0.0f, -90.0f, 0.0f});
    add("Letrero_Dpto_Informatica", "Sala_Profesores_315", {11.84f, Y3 + 1.82f, 3.65f}, {1.78f, 1.14f, 0.03f},
        (texLetreroDptoInfo != 0) ? glm::vec3(1.0f) : glm::vec3(0.45f, 0.08f, 0.14f),
        false, false, texLetreroDptoInfo, {0.0f, -90.0f, 0.0f});

    // Mesa larga de reuniones con mantel marron oscuro y sillas
    add("Mesa_Reuniones_Prof", "Sala_Profesores_315", {8.65f, Y3 + 0.40f, 5.10f}, {1.35f, 0.80f, 3.40f}, {0.34f, 0.18f, 0.13f});
    for (int s = 0; s < 4; ++s) {
        float sz = 3.85f + s * 0.82f;
        add("Silla_Prof_O_" + std::to_string(s + 1), "Sala_Profesores_315", {7.70f, Y3 + 0.25f, sz}, {0.42f, 0.50f, 0.42f}, p3DoorWood, false);
        add("Silla_Prof_E_" + std::to_string(s + 1), "Sala_Profesores_315", {9.60f, Y3 + 0.25f, sz}, {0.42f, 0.50f, 0.42f}, p3DoorWood, false);
    }

    // Sillones oscuros al fondo (junto a ventana Sur Z = 7.95)
    glm::vec3 darkSofa{0.18f, 0.14f, 0.13f};
    add("Sillon_Prof_Fondo_Asiento", "Sala_Profesores_315", {9.25f, Y3 + 0.24f, 7.82f}, {2.90f, 0.42f, 0.78f}, darkSofa, false);
    add("Sillon_Prof_Fondo_Resp",    "Sala_Profesores_315", {9.25f, Y3 + 0.62f, 8.15f}, {2.90f, 0.54f, 0.18f}, darkSofa, false);
    add("Sillon_Prof_Indiv_Asiento", "Sala_Profesores_315", {11.15f, Y3 + 0.24f, 7.82f}, {0.78f, 0.42f, 0.78f}, darkSofa, false);
    add("Sillon_Prof_Indiv_Resp",    "Sala_Profesores_315", {11.15f, Y3 + 0.62f, 8.15f}, {0.78f, 0.54f, 0.18f}, darkSofa, false);

    // Dispensador de agua sobre mesita con mantel beige en pared Este al fondo
    add("Mesa_Dispensador_Prof",  "Sala_Profesores_315", {11.42f, Y3 + 0.40f, 6.45f}, {0.72f, 0.80f, 1.15f}, {0.82f, 0.78f, 0.70f}, false);
    add("Dispensador_Base_Prof",  "Sala_Profesores_315", {11.48f, Y3 + 1.04f, 6.65f}, {0.34f, 0.48f, 0.34f}, {0.14f, 0.15f, 0.18f}, false);
    add("Dispensador_Bidon_Prof", "Sala_Profesores_315", {11.48f, Y3 + 1.48f, 6.65f}, {0.28f, 0.44f, 0.28f}, {0.30f, 0.62f, 0.90f}, false);

    // 5. Secretaria_317_Oficina_316 (X: +12 a +16) - Puerta en X = +14.0
    addWallX("Pared_Sec317_Sur",  "Secretaria_317_Oficina_316", 12.0f, 16.0f, 8.5f, panelBlue);
    addWallZ("Pared_Sec317_Este", "Secretaria_317_Oficina_316", 16.0f, 1.6f, 8.5f, wallGray);
    addWallWithDoorX("Sec317_Pasillo", "Secretaria_317_Oficina_316", 12.0f, 16.0f, 1.6f, 14.0f, wallGray, 1.0f);
    addWallX("Tabique_317_316", "Secretaria_317_Oficina_316", 12.0f, 14.6f, 5.2f, partWall);
    add("Escritorio_Sec317", "Secretaria_317_Oficina_316", {13.6f, Y3 + 0.42f, 3.6f}, {1.8f, 0.84f, 0.85f}, deskWood);
    add("Escritorio_Ofi316", "Secretaria_317_Oficina_316", {14.0f, Y3 + 0.42f, 7.0f}, {2.0f, 0.84f, 0.90f}, deskWood);

    // 6. Laboratorio_C_318 (X: +16 a +23) con mesas de computadoras - Puerta en X = +19.0
    addWallX("Pared_LabC_Sur",  "Laboratorio_C_318", 16.0f, 23.0f, 8.5f, panelBlue);
    addWallZ("Pared_LabC_Este", "Laboratorio_C_318", 23.0f, 1.6f, 8.5f, wallGray);
    addWallWithDoorX("LabC_Pasillo", "Laboratorio_C_318", 16.0f, 23.0f, 1.6f, 19.0f, wallGray, 1.0f);
    for (int r = 0; r < 3; ++r) {
        float z = 3.8f + r * 1.75f;
        add("MesaPC_LabC_Izq_" + std::to_string(r + 1), "Laboratorio_C_318", {17.1f, Y3 + 0.42f, z}, {1.6f, 0.84f, 0.95f}, pcDeskCol);
        add("Monitor_LabC_Izq_" + std::to_string(r + 1), "Laboratorio_C_318", {17.1f, Y3 + 1.02f, z}, {0.42f, 0.34f, 0.12f}, monitorCol, false);
        add("MesaPC_LabC_Der_" + std::to_string(r + 1), "Laboratorio_C_318", {21.3f, Y3 + 0.42f, z}, {2.4f, 0.84f, 0.95f}, pcDeskCol);
        add("Monitor_LabC_Der_" + std::to_string(r + 1), "Laboratorio_C_318", {20.7f, Y3 + 1.02f, z}, {0.42f, 0.34f, 0.12f}, monitorCol, false);
        add("Monitor_LabC_DerB_" + std::to_string(r + 1), "Laboratorio_C_318", {21.9f, Y3 + 1.02f, z}, {0.42f, 0.34f, 0.12f}, monitorCol, false);
    }

    // =========================================================================
    // CAJA DE ESCALERA 01 (ESTE: X = 23.0 a 28.0) DESCENDIENDO 3ER -> 2DO -> 1ER PISO
    // =========================================================================

    // Senal verde en la entrada de Escalera 01 en el 3er piso
    add("Senal_Escalera01_Piso3", "Escalera_01", {22.6f, Y3 + 2.85f, 0.0f}, {0.35f, 0.45f, 1.8f}, exitGreen, false);

    // Muros de la caja de escalera en amarillo ocre real (0.84, 0.67, 0.34), peldanos gris terrazo y barandas madera oscura
    addWallX("Muro_Escalera01_Norte", "Escalera_01", 22.0f, 28.1f, -2.2f, escOchreWall, 9.6f, Y1, true);
    addWallZ("Muro_Escalera01_Este",  "Escalera_01", 28.1f, -2.2f,  2.2f, escOchreWall, 9.6f, Y1, true);
    add("Columna_Esc01_SO", "Escalera_01", {23.0f, 4.8f, 2.2f}, {0.28f, 9.6f, 0.28f}, escOchreWall, false);
    add("Columna_Esc01_SE", "Escalera_01", {28.1f, 4.8f, 2.2f}, {0.28f, 9.6f, 0.28f}, escOchreWall, false);
    // Barandas de madera oscura (0.35, 0.22, 0.14)
    add("Baranda_Esc01_Sur_P3",    "Escalera_01", {25.55f, Y3 + 0.55f, 2.15f}, {5.1f, 0.12f, 0.12f}, escRailWood, false);
    add("Baranda_Esc01_Sur_P2",    "Escalera_01", {25.55f, Y2 + 0.55f, 2.15f}, {5.1f, 0.12f, 0.12f}, escRailWood, false);
    add("Baranda_Esc01_Centro_32", "Escalera_01", {24.6f,  4.8f + 0.7f, 0.0f}, {2.9f, 0.9f,  0.10f}, escRailWood, false);
    add("Baranda_Esc01_Centro_21", "Escalera_01", {24.6f,  1.6f + 0.7f, 0.0f}, {2.9f, 0.9f,  0.10f}, escRailWood, false);

    // --- Tramo 3er Piso (Y=6.4) -> 2do Piso (Y=3.2): 16 peldanos gris terrazo con descanso en Y=4.8 ---
    for (int i = 0; i < 8; ++i) {
        float x = 23.375f + i * 0.35f;
        float yTop = Y3 - (i + 1) * 0.20f;
        add("Escalon_3a2_A_" + std::to_string(i + 1), "Escalera_01",
            {x, yTop - 0.10f, -1.1f}, {0.36f, 0.20f, 1.8f}, escTerrazzo, false);
    }
    add("Descanso_3_2", "Escalera_01", {27.0f, 4.70f, 0.0f}, {2.0f, 0.20f, 4.2f}, escTerrazzo, false);
    for (int i = 0; i < 8; ++i) {
        float x = 25.825f - i * 0.35f;
        float yTop = 4.8f - (i + 1) * 0.20f;
        add("Escalon_3a2_B_" + std::to_string(i + 1), "Escalera_01",
            {x, yTop - 0.10f, 1.1f}, {0.36f, 0.20f, 1.8f}, escTerrazzo, false);
    }

    // =========================================================================
    // 2DO PISO REAL v3 (Y = 3.2m): GEOMETRIA ARQUITECTONICA LIMPIA + TEXTURAS HOMOGRAFICAS
    // =========================================================================
    glm::vec3 piso2Polished = {0.48f, 0.50f, 0.52f};
    glm::vec3 piso2Runner   = {0.52f, 0.54f, 0.56f};
    glm::vec3 wallCream     = {0.84f, 0.82f, 0.76f};
    glm::vec3 ceilingCream  = {0.88f, 0.87f, 0.84f};
    glm::vec3 woodOrange    = {0.72f, 0.48f, 0.24f};
    glm::vec3 signBlueP2    = {0.10f, 0.34f, 0.72f};
    glm::vec3 signWhite     = {0.95f, 0.96f, 0.97f};
    glm::vec3 extRed        = {0.84f, 0.10f, 0.10f};
    glm::vec3 darkMetal     = {0.14f, 0.15f, 0.18f};
    glm::vec3 chromeMetal   = {0.80f, 0.82f, 0.85f};
    glm::vec3 trayGray      = {0.56f, 0.58f, 0.61f};
    glm::vec3 baseboardGray = {0.58f, 0.59f, 0.61f};
    glm::vec3 lumWhite      = {0.98f, 0.99f, 1.00f};
    glm::vec3 doorDarkWood  = {44.0f / 255.0f, 35.0f / 255.0f, 34.0f / 255.0f};
    glm::vec3 glassCyanGray = {0.58f, 0.70f, 0.74f};
    glm::vec3 binDarkGreen  = {0.10f, 0.36f, 0.16f};
    glm::vec3 binRed        = {0.82f, 0.12f, 0.12f};

    auto addExtintor = [&](const std::string& name, const std::string& room, float x, float zWall, float normalZ) {
        float zBody = zWall + normalZ * 0.14f;
        float zSign = zWall + normalZ * 0.025f;
        glm::vec3 signRot = (normalZ < 0.0f) ? glm::vec3(0.0f, 180.0f, 0.0f) : glm::vec3(0.0f);
        add(name, room, {x, Y2 + 1.12f, zBody}, {0.16f, 0.54f, 0.16f}, extRed, false);
        add(name + "_Valvula", room, {x, Y2 + 1.43f, zBody}, {0.10f, 0.10f, 0.10f}, darkMetal, false);
        add(name + "_Manguera", room, {x + 0.09f, Y2 + 1.24f, zBody}, {0.035f, 0.34f, 0.035f}, darkMetal, false);
        add(name + "_Cartel", room, {x, Y2 + 1.74f, zSign}, {0.26f, 0.36f, 0.03f},
            (texExtintorSenalPiso2 != 0) ? glm::vec3(1.0f) : extRed, false, false, texExtintorSenalPiso2, signRot);
    };

    // --- A. Hall de llegada de Escalera 01 (X = 20 a 26, Y = 3.2f) ---
    // Losas texturizadas dejando libre el hueco de Escalera 01 (X = 23.2..28.0, Z = -2.2..+2.2)
    glm::vec3 floorTint = (texPisoPiso2 != 0) ? glm::vec3(0.95f) : piso2Polished;
    add("Losa_Hall_Piso2_Oeste", "Hall_Piso2", {21.6f, Y2 - 0.10f,  0.0f}, {3.2f, 0.20f, 9.0f}, floorTint, false, false, texPisoPiso2);
    add("Losa_Hall_Piso2_Norte", "Hall_Piso2", {24.6f, Y2 - 0.10f, -3.35f}, {2.8f, 0.20f, 2.3f}, floorTint, false, false, texPisoPiso2);
    add("Losa_Hall_Piso2_Sur",   "Hall_Piso2", {24.6f, Y2 - 0.10f,  3.35f}, {2.8f, 0.20f, 2.3f}, floorTint, false, false, texPisoPiso2);
    add("Techo_Hall_Piso2",      "Hall_Piso2", {21.6f, Y2 + 2.98f,  0.0f}, {3.2f, 0.04f, 9.0f}, ceilingCream, false);

    // Pared crema real (hall_escalera_piso2.jpg) y muros laterales revestidos madera/naranja (muro_madera_hall_piso2.jpg)
    addWallX("Pared_Hall_Piso2_Crema_Norte", "Hall_Piso2", 20.0f, 26.0f, -4.5f, wallCream, 3.0f, Y2, true);
    add("Revestimiento_Crema_Hall_N", "Hall_Piso2", {23.0f, Y2 + 1.50f, -2.08f}, {5.8f, 3.0f, 0.06f},
        (texHallEscaleraPiso2 != 0) ? glm::vec3(1.0f) : wallCream, false, false, texHallEscaleraPiso2);
    addWallZ("Muro_Madera_Hall_Piso2_OesteN", "Hall_Piso2", 20.0f, -4.5f, -2.17f, woodOrange, 3.0f, Y2, true);
    addWallZ("Muro_Madera_Hall_Piso2_OesteS", "Hall_Piso2", 20.0f,  2.17f, 4.5f, woodOrange, 3.0f, Y2, true);
    // Paneles decorativos con textura real de madera orientados correctamente (UV derecho con rotY = 90)
    if (texMuroMaderaHallPiso2 != 0) {
        add("Revestimiento_Madera_Hall_OesteS", "Hall_Piso2", {20.12f, Y2 + 1.50f,  3.335f}, {2.33f, 3.0f, 0.04f},
            glm::vec3(1.0f), false, false, texMuroMaderaHallPiso2, {0.0f, 90.0f, 0.0f});
        add("Revestimiento_Madera_Hall_OesteN", "Hall_Piso2", {20.12f, Y2 + 1.50f, -3.335f}, {2.33f, 3.0f, 0.04f},
            glm::vec3(1.0f), false, false, texMuroMaderaHallPiso2, {0.0f, 90.0f, 0.0f});
    }
    addWallX("Muro_Madera_Hall_Piso2_Sur", "Hall_Piso2", 20.0f, 26.0f, 4.5f,
        (texMuroMaderaHallPiso2 != 0) ? glm::vec3(1.0f) : woodOrange, 1.35f, Y2, true);
    objects.back().textureID = texMuroMaderaHallPiso2;
    add("Remate_Muro_Madera_Sur", "Hall_Piso2", {23.0f, Y2 + 1.39f, 4.5f}, {6.05f, 0.08f, 0.24f}, wallCream, false);

    // Carteles azules "2° PISO" con textura homografica real (cartel_2piso.jpg), senal "SALIDA", extintor y luminarias
    add("Marco_Cartel_2doPiso_Arco", "Hall_Piso2", {20.08f, Y2 + 2.66f, 0.0f}, {0.62f, 0.56f, 0.07f}, signWhite, false, false, 0, {0.0f, 90.0f, 0.0f});
    add("Cartel_Azul_2doPiso_Arco",  "Hall_Piso2", {20.12f, Y2 + 2.66f, 0.0f}, {0.54f, 0.50f, 0.04f},
        (texCartel2Piso != 0) ? glm::vec3(1.0f) : signBlueP2, false, false, texCartel2Piso, {0.0f, 90.0f, 0.0f});
    add("Marco_Cartel_2doPiso_Muro", "Hall_Piso2", {20.15f, Y2 + 2.15f, 3.25f}, {0.72f, 0.78f, 0.05f}, signWhite, false, false, 0, {0.0f, 90.0f, 0.0f});
    add("Cartel_Azul_2doPiso",       "Hall_Piso2", {20.18f, Y2 + 2.15f, 3.25f}, {0.64f, 0.70f, 0.03f},
        (texCartel2Piso != 0) ? glm::vec3(1.0f) : signBlueP2, false, false, texCartel2Piso, {0.0f, 90.0f, 0.0f});
    add("Marco_Senal_Salida_HallP2", "Hall_Piso2", {23.0f,  Y2 + 2.55f, -1.1f}, {0.22f, 0.46f, 1.28f}, signWhite, false);
    add("Senal_Salida_Hall_Piso2",   "Hall_Piso2", {22.98f, Y2 + 2.55f, -1.1f}, {0.24f, 0.38f, 1.18f}, exitGreen, false);
    addExtintor("Extintor_Hall_Piso2", "Hall_Piso2", 21.3f, -2.05f, +1.0f);
    add("Luminaria_Hall_Piso2_1", "Hall_Piso2", {21.5f, Y2 + 2.94f,  0.0f}, {1.20f, 0.05f, 0.36f}, lumWhite, false);
    add("Luminaria_Hall_Piso2_2", "Hall_Piso2", {21.5f, Y2 + 2.94f,  2.8f}, {1.20f, 0.05f, 0.36f}, lumWhite, false);

    // --- B. Pasadizo principal del 2do Piso (X: +20 hasta -22, ancho 4.34m en Z, altura 3.30m) ---
    const float p2WidthZ  = 4.34f;
    const float p2HalfZ   = p2WidthZ * 0.5f;   // 2.17m (izq = +2.17m Sur, der = -2.17m Norte al caminar +20 -> -22)
    const float p2WallH   = 3.30f;             // ALTURA_PARED = 3.30m del script de fotogrametria
    const float p2WallCY  = (Y2 - 0.12f) + p2WallH * 0.5f; // 3.08..6.38m: altura real 3.30m sin sobresalir al 1er ni 3er piso
    const float p2DoorH   = 2.15f;             // ALTURA_PUERTA = 2.15m
    const float p2GlassH  = 3.05f - p2DoorH;   // Vidrio superior: 2.15m a 3.05m (0.90m)
    const float p2FrameD  = 0.13f;             // Profundidad real del marco de puerta (m)
    const float p2LeafT   = 0.05f;             // Espesor de la hoja empotrada (m)

    // Mapeo lineal de coordenadas Y de Blender ([-8.30, 14.00]) al eje X del pasadizo (+20.0 -> -22.0)
    const float bYMin = -8.30f;
    const float bYMax = 14.00f;
    const float p2XStart = 20.0f;
    const float p2XEnd   = -22.0f;
    auto mapBlenderYtoX = [&](float by) {
        float t = (by - bYMin) / (bYMax - bYMin);
        return p2XStart + t * (p2XEnd - p2XStart);
    };

    // Piso texturizado en tramos (para mantener nitidez de piso_piso2.jpg) y techo texturizado (techo_piso2.jpg)
    add("Piso_Pasillo_Piso2_Base", "Pasillo_Piso2", {-1.5f, Y2 - 0.10f, 0.0f}, {43.0f, 0.20f, p2WidthZ + 0.44f}, piso2Polished, false);
    for (int seg = 0; seg < 4; ++seg) {
        float sx0 = 20.0f - seg * 10.75f;
        float sx1 = sx0 - 10.75f;
        add("Piso_Pasillo_Piso2_Tex_" + std::to_string(seg + 1), "Pasillo_Piso2",
            {(sx0 + sx1) * 0.5f, Y2 + 0.008f, 0.0f}, {10.75f, 0.016f, p2WidthZ + 0.06f},
            (texPisoPiso2 != 0) ? glm::vec3(1.0f) : piso2Runner, false, false, texPisoPiso2);
    }
    add("Techo_Pasillo_Piso2", "Pasillo_Piso2", {-1.0f, Y2 + 2.98f, 0.0f}, {42.0f, 0.04f, p2WidthZ + 0.24f},
        (texTechoPiso2 != 0) ? glm::vec3(1.0f) : ceilingCream, false, false, texTechoPiso2, {0.0f, 180.0f, 0.0f});

    // Vigas estructurales transversales en el techo (como en el video real)
    for (int v = 0; v < 7; ++v) {
        float vx = 19.5f - v * 6.8f;
        add("Viga_Techo_Piso2_" + std::to_string(v + 1), "Pasillo_Piso2",
            {vx, Y2 + 2.89f, 0.0f}, {0.28f, 0.18f, p2WidthZ + 0.04f}, wallCream, false);
    }

    // Pared Izquierda texturizada sin franjas (Blender izq: y = -8.30..12.00 -> X = +20.00..-18.23, Z = +2.17)
    float xIzq0 = mapBlenderYtoX(-8.30f);
    float xIzq1 = mapBlenderYtoX(12.00f);
    float lenIzq = std::abs(xIzq0 - xIzq1);
    add("Pared_Izq_Piso2_Textura", "Pasillo_Piso2",
        {(xIzq0 + xIzq1) * 0.5f, p2WallCY, p2HalfZ + wallT * 0.5f},
        {lenIzq, p2WallH, wallT},
        (texParedIzqPiso2 != 0) ? glm::vec3(1.0f) : wallCream,
        true, false, texParedIzqPiso2, {0.0f, 180.0f, 0.0f});
    add("Zocalo_Izq_Piso2", "Pasillo_Piso2", {(xIzq0 + xIzq1) * 0.5f, Y2 + 0.06f, p2HalfZ - 0.015f}, {lenIzq, 0.12f, 0.03f}, baseboardGray, false);
    addWallX("Pared_Izq_Piso2_Fondo", "Pasillo_Piso2", -19.2f, xIzq1, p2HalfZ + wallT * 0.5f, wallCream, 3.0f, Y2, true);

    // Pared Derecha texturizada sin franjas (Blender der: y = -7.80..14.00 -> X = +19.06..-22.00, Z = -2.17)
    float xDer0 = mapBlenderYtoX(-7.80f);
    float xDer1 = mapBlenderYtoX(14.00f);
    float lenDer = std::abs(xDer0 - xDer1);
    add("Pared_Der_Piso2_Textura", "Pasillo_Piso2",
        {(xDer0 + xDer1) * 0.5f, p2WallCY, -(p2HalfZ + wallT * 0.5f)},
        {lenDer, p2WallH, wallT},
        (texParedDerPiso2 != 0) ? glm::vec3(1.0f) : wallCream,
        true, false, texParedDerPiso2, {0.0f, 180.0f, 0.0f});
    add("Zocalo_Der_Piso2", "Pasillo_Piso2", {(xDer0 + xDer1) * 0.5f, Y2 + 0.06f, -(p2HalfZ - 0.015f)}, {lenDer, 0.12f, 0.03f}, baseboardGray, false);
    addWallX("Pared_Der_Piso2_Inicio", "Pasillo_Piso2", xDer0, 20.0f, -(p2HalfZ + wallT * 0.5f), wallCream, 3.0f, Y2, true);

    // 6 Puertas de madera oscura con MARCOS DE PROFUNDIDAD REAL, hoja texturizada (puerta_piso2.jpg) y vidrios superiores
    struct PuertaPiso2Spec {
        const char* sufijo;
        bool esIzq;
        float yA;
        float yB;
    };
    PuertaPiso2Spec puertasP2[6] = {
        {"I1", true,  -4.1f, -2.4f},
        {"I2", true,   0.1f,  1.9f},
        {"I3", true,   7.8f,  8.9f},
        {"I4", true,  10.6f, 11.9f},
        {"D1", false, -4.1f, -2.4f},
        {"D2", false,  4.4f,  6.0f}
    };
    for (const auto& p : puertasP2) {
        float xA = mapBlenderYtoX(p.yA);
        float xB = mapBlenderYtoX(p.yB);
        float cx = (xA + xB) * 0.5f;
        float w  = std::abs(xA - xB);
        float jambaW = 0.09f;
        float signZ = p.esIzq ? 1.0f : -1.0f;
        float zFrame = signZ * (p2HalfZ - p2FrameD * 0.5f);   // marco sobresale 13 cm hacia el pasillo
        float zLeaf  = signZ * (p2HalfZ - p2LeafT * 0.5f - 0.015f); // hoja empotrada con profundidad real dentro del marco
        float zGlass = signZ * (p2HalfZ - 0.045f);
        glm::vec3 leafRot = p.esIzq ? glm::vec3(0.0f, 180.0f, 0.0f) : glm::vec3(0.0f);

        // Marco exterior profundo: jambas laterales, cabezal y travesano
        add(std::string("Marco_Piso2_") + p.sufijo + "_JambaA", "Pasillo_Piso2",
            {cx - w * 0.5f + jambaW * 0.5f, Y2 + (p2DoorH + p2GlassH) * 0.5f, zFrame}, {jambaW, p2DoorH + p2GlassH + 0.04f, p2FrameD}, doorDarkWood, false);
        add(std::string("Marco_Piso2_") + p.sufijo + "_JambaB", "Pasillo_Piso2",
            {cx + w * 0.5f - jambaW * 0.5f, Y2 + (p2DoorH + p2GlassH) * 0.5f, zFrame}, {jambaW, p2DoorH + p2GlassH + 0.04f, p2FrameD}, doorDarkWood, false);
        add(std::string("Marco_Piso2_") + p.sufijo + "_Cabezal", "Pasillo_Piso2",
            {cx, Y2 + p2DoorH + p2GlassH + 0.02f, zFrame}, {w + 0.04f, 0.08f, p2FrameD}, doorDarkWood, false);
        add(std::string("Marco_Piso2_") + p.sufijo + "_H", "Pasillo_Piso2",
            {cx, Y2 + p2DoorH, zFrame}, {w, 0.08f, p2FrameD}, doorDarkWood, false);
        add(std::string("Marco_Piso2_") + p.sufijo + "_V", "Pasillo_Piso2",
            {cx, Y2 + (p2DoorH + p2GlassH) * 0.5f, zFrame}, {0.06f, p2DoorH + p2GlassH, p2FrameD * 0.92f}, doorDarkWood, false);

        // Hoja de puerta empotrada con textura real (puerta_piso2.jpg) y manija metalica
        add(std::string("Puerta_Piso2_") + p.sufijo, "Pasillo_Piso2",
            {cx, Y2 + p2DoorH * 0.5f, zLeaf}, {w - 2.0f * jambaW, p2DoorH - 0.04f, p2LeafT},
            (texPuertaPiso2 != 0) ? glm::vec3(1.0f) : doorDarkWood, false, false, texPuertaPiso2, leafRot);
        add(std::string("Manija_Piso2_") + p.sufijo, "Pasillo_Piso2",
            {cx + 0.12f, Y2 + 1.00f, zLeaf - signZ * 0.045f}, {0.14f, 0.04f, 0.05f}, chromeMetal, false);

        // Vidrio superior (2.15m a 3.05m) con barrotes verticales metalicos
        add(std::string("Vidrio_Piso2_") + p.sufijo, "Pasillo_Piso2",
            {cx, Y2 + p2DoorH + p2GlassH * 0.5f, zGlass}, {w - 2.0f * jambaW, p2GlassH - 0.04f, 0.03f}, glassCyanGray, false);
        for (int b = -1; b <= 1; b += 2) {
            add(std::string("Reja_Vidrio_P2_") + p.sufijo + (b < 0 ? "_A" : "_B"), "Pasillo_Piso2",
                {cx + b * (w * 0.24f), Y2 + p2DoorH + p2GlassH * 0.5f, zGlass - signZ * 0.015f},
                {0.025f, p2GlassH - 0.04f, 0.025f}, darkMetal, false);
        }
    }

    // Bandeja portacables gris en el techo lado izquierdo (Z = +1.72m) con tuberias paralelas y soportes
    add("Bandeja_Portacables_Piso2", "Pasillo_Piso2", {-0.85f, Y2 + 2.76f, 1.72f}, {41.3f, 0.05f, 0.42f}, trayGray, false);
    add("Bandeja_Borde_Int_Piso2",   "Pasillo_Piso2", {-0.85f, Y2 + 2.79f, 1.52f}, {41.3f, 0.09f, 0.03f}, trayGray, false);
    add("Bandeja_Borde_Ext_Piso2",   "Pasillo_Piso2", {-0.85f, Y2 + 2.79f, 1.92f}, {41.3f, 0.09f, 0.03f}, trayGray, false);
    for (int t = 0; t < 3; ++t) {
        add("Tuberia_Bandeja_Piso2_" + std::to_string(t + 1), "Pasillo_Piso2",
            {-0.85f, Y2 + 2.80f, 1.60f + t * 0.12f}, {41.3f, 0.035f, 0.035f}, darkMetal, false);
    }
    for (int i = 0; i < 11; ++i) {
        float sx = 19.0f - i * 4.0f;
        add("Soporte_Bandeja_Piso2_" + std::to_string(i + 1), "Pasillo_Piso2",
            {sx, Y2 + 2.86f, 1.72f}, {0.05f, 0.20f, 0.46f}, railMetal, false);
    }

    // Luminarias blancas rectangulares con carcasa en el techo a lo largo del pasadizo
    for (int i = 0; i < 9; ++i) {
        float lx = 18.0f - i * 4.5f;
        add("Carcasa_Luminaria_Piso2_" + std::to_string(i + 1), "Pasillo_Piso2",
            {lx, Y2 + 2.95f, 0.0f}, {1.38f, 0.04f, 0.44f}, trayGray, false);
        add("Luminaria_Piso2_" + std::to_string(i + 1), "Pasillo_Piso2",
            {lx, Y2 + 2.92f, 0.0f}, {1.30f, 0.04f, 0.36f}, lumWhite, false);
    }

    // Extintores rojos en la pared izquierda (posiciones reales de pared_izq_piso2.jpg)
    addExtintor("Extintor_Pasillo_Piso2_1", "Pasillo_Piso2", mapBlenderYtoX(-6.8f), p2HalfZ, -1.0f);
    addExtintor("Extintor_Pasillo_Piso2_2", "Pasillo_Piso2", mapBlenderYtoX(6.5f),  p2HalfZ, -1.0f);

    // Tacho verde oscuro en lado izquierdo del pasadizo
    add("Tacho_Verde_Piso2",      "Pasillo_Piso2", {14.8f, Y2 + 0.36f, 1.82f}, {0.42f, 0.72f, 0.36f}, binDarkGreen, false);
    add("Tacho_Verde_Piso2_Tapa", "Pasillo_Piso2", {14.8f, Y2 + 0.76f, 1.82f}, {0.46f, 0.10f, 0.40f}, {0.07f, 0.26f, 0.11f}, false);

    // Panel informativo inclinado "FICBA" en el lado derecho con textura homografica real (panel_info_piso2.jpg)
    float xPanelInfo = mapBlenderYtoX(-7.0f);
    add("Panel_Info_Piso2_Marco",   "Pasillo_Piso2", {xPanelInfo, Y2 + 0.94f, -1.80f}, {1.45f, 1.62f, 0.08f}, darkMetal, false, false, 0, {12.0f, 0.0f, 0.0f});
    add("Panel_Info_Piso2_Afiche",  "Pasillo_Piso2", {xPanelInfo, Y2 + 0.96f, -1.75f}, {1.34f, 1.48f, 0.03f},
        (texPanelInfoPiso2 != 0) ? glm::vec3(1.0f) : glm::vec3(0.18f, 0.44f, 0.72f), false, false, texPanelInfoPiso2, {12.0f, 0.0f, 0.0f});
    add("Panel_Info_Piso2_PieIzq",  "Pasillo_Piso2", {xPanelInfo - 0.58f, Y2 + 0.12f, -1.62f}, {0.08f, 0.24f, 0.50f}, darkMetal, false);
    add("Panel_Info_Piso2_PieDer",  "Pasillo_Piso2", {xPanelInfo + 0.58f, Y2 + 0.12f, -1.62f}, {0.08f, 0.24f, 0.50f}, darkMetal, false);

    // Tacho rojo cerca del fondo oeste del 2do piso
    float xTachoRojo = mapBlenderYtoX(13.0f);
    add("Tacho_Rojo_Piso2",      "Pasillo_Piso2", {xTachoRojo, Y2 + 0.36f, -1.82f}, {0.44f, 0.72f, 0.38f}, binRed, false);
    add("Tacho_Rojo_Piso2_Tapa", "Pasillo_Piso2", {xTachoRojo, Y2 + 0.78f, -1.82f}, {0.46f, 0.16f, 0.40f}, {0.74f, 0.10f, 0.10f}, false);

    // --- Tramo 2do Piso (Y=3.2) -> 1er Piso (Y=0.0): 16 peldanos en U con descanso en Y=1.6 ---
    for (int i = 0; i < 8; ++i) {
        float x = 23.375f + i * 0.35f;
        float yTop = Y2 - (i + 1) * 0.20f;
        add("Escalon_2a1_A_" + std::to_string(i + 1), "Escalera_01",
            {x, yTop - 0.10f, -1.1f}, {0.36f, 0.20f, 1.8f}, stairOrg, false);
    }
    add("Descanso_2_1", "Escalera_01", {27.0f, 1.50f, 0.0f}, {2.0f, 0.20f, 4.2f}, floorBlue, false);
    for (int i = 0; i < 8; ++i) {
        float x = 25.825f - i * 0.35f;
        float yTop = 1.6f - (i + 1) * 0.20f;
        add("Escalon_2a1_B_" + std::to_string(i + 1), "Escalera_01",
            {x, yTop - 0.10f, 1.1f}, {0.36f, 0.20f, 1.8f}, stairOrg, false);
    }

    // --- 1ER PISO / PLANTA BAJA (Y = 0.0m): Hall de salida (X: 18.0 a 30.0, Z: -6.0 a +6.0) ---
    add("Piso_Exterior_PlantaBaja", "Salida_Principal_Piso1", {24.0f, -0.1f, 0.0f}, {12.0f, 0.2f, 12.0f}, groundGray, false);
    add("Ruta_Salida_Piso1",        "Salida_Principal_Piso1", {21.5f,  0.01f, 3.0f}, {3.2f, 0.02f, 5.6f}, floorBlue, false);
    add("Zona_Segura_Piso1",        "Salida_Principal_Piso1", {21.5f,  0.02f, 5.2f}, {3.6f, 0.02f, 1.6f}, {0.18f, 0.58f, 0.30f}, false);
    addWallX("Pared_Piso1_Norte",   "Salida_Principal_Piso1", 18.0f, 30.0f, -6.0f, wallGray, 3.2f, Y1, true);
    addWallZ("Pared_Piso1_Oeste",   "Salida_Principal_Piso1", 18.0f, -6.0f,  6.0f, wallGray, 3.2f, Y1, true);
    addWallZ("Pared_Piso1_Este",    "Salida_Principal_Piso1", 30.0f, -6.0f,  6.0f, wallGray, 3.2f, Y1, true);
    // Pared Sur de Planta Baja con puerta amplia de salida (ancho 3.4m en X = 19.8 a 23.2)
    addWallX("Pared_Piso1_Sur_Izq", "Salida_Principal_Piso1", 18.0f, 19.8f,  6.0f, panelBlue, 3.2f, Y1, true);
    addWallX("Pared_Piso1_Sur_Der", "Salida_Principal_Piso1", 23.2f, 30.0f,  6.0f, panelBlue, 3.2f, Y1, true);
    add("Dintel_Salida_Piso1",      "Salida_Principal_Piso1", {21.5f, 2.80f, 6.0f}, {3.4f, 0.80f, wallT}, panelBlue, false);
    add("Puerta_Salida_Piso1_Izq",  "Salida_Principal_Piso1", {19.9f, 1.20f, 6.75f}, {0.12f, 2.4f, 1.5f}, doorWood, false);
    add("Puerta_Salida_Piso1_Der",  "Salida_Principal_Piso1", {23.1f, 1.20f, 6.75f}, {0.12f, 2.4f, 1.5f}, doorWood, false);
    add("Salida_Principal_Piso1",   "Salida_Principal_Piso1", {21.5f, 2.95f, 5.82f}, {3.2f, 0.55f, 0.25f}, exitGreen, false);

    // =========================================================================
    // CIERRE EXTREMO OESTE 2DO PISO (Sin salida ni escalera secundaria Oeste)
    // =========================================================================
    addWallZ("Pared_CierreOeste_Piso2", "Pasillo_Piso2", -22.90f, -2.0f, 2.0f, wallCream, 3.2f, Y2, true);

    // =========================================================================
    // OBSTACULOS DINAMICOS EN 3ER PISO (Desactivados inicialmente)
    // =========================================================================
    add("Obstaculo_Escalera_01", "Pasillo_Piso3", {20.0f, Y3 + 0.9f, 0.0f}, {1.2f, 1.8f, 2.8f}, {0.85f, 0.22f, 0.12f}, true, true);
    objects.back().active = false;

    add("Obstaculo_Pasillo_Centro", "Pasillo_Piso3", {0.0f, Y3 + 0.9f, 0.0f}, {1.2f, 1.8f, 2.8f}, {0.85f, 0.22f, 0.12f}, true, true);
    objects.back().active = false;

    add("Obstaculo_Puerta_Este_LabA", "Laboratorio_A_314", {5.0f, Y3 + 0.85f, 1.6f},
        {0.90f, 1.70f, 0.30f}, {0.85f, 0.22f, 0.12f}, true, true);
    objects.back().active = false;
    add("Obstaculo_Puerta_Oeste_LabA", "Laboratorio_A_314", {-2.0f, Y3 + 0.85f, 1.6f},
        {0.90f, 1.70f, 0.30f}, {0.85f, 0.22f, 0.12f}, true, true);
    objects.back().active = false;

    add("Obstaculo_Foco_Seleccionado", "Dinamico", {0.0f, Y3 + 0.75f, 0.0f},
        {1.10f, 1.50f, 1.10f}, {1.0f, 0.32f, 0.07f}, true, true);
    objects.back().active = false;

    // Foco de incendio dinamico dentro/junto a la puerta de Laboratorio_A (deja libre X=5.0 para evacuar hacia la Mampara)
    add("Obstaculo_Incendio_LabA", "Laboratorio_A_314", {3.35f, Y3 + 0.65f, 4.55f}, {1.50f, 1.30f, 1.50f}, {0.96f, 0.22f, 0.05f}, true, true);
    objects.back().active = false;
    add("Foco_Incendio_LabA_Llama1", "Laboratorio_A_314", {3.35f, Y3 + 1.48f, 4.55f}, {0.90f, 1.05f, 0.90f}, {1.00f, 0.58f, 0.08f}, false, true);
    objects.back().active = false;
    add("Foco_Incendio_LabA_Llama2", "Laboratorio_A_314", {4.15f, Y3 + 0.60f, 2.65f}, {0.80f, 1.20f, 0.80f}, {0.98f, 0.30f, 0.06f}, false, true);
    objects.back().active = false;
}

bool Scene::loadOBJIntoMesh(LoadedOBJMesh& target,
                            const std::string& objPath,
                            const std::string& texPath,
                            bool usePrimaryAvatarFallbacks) {
    struct ModelCandidate {
        std::string obj;
        std::vector<std::string> textures;
    };

    std::vector<ModelCandidate> candidates;
    if (usePrimaryAvatarFallbacks) {
        const std::string primaryObj  = "assets/models/avatar_tpose.obj";
        const std::string fallbackObj = "assets/models/3DModel.obj";

        // 1. Buscar primero assets/models/avatar_tpose.obj y su textura
        std::vector<std::string> primaryTexs;
        if (!texPath.empty() && texPath.find("avatar_tpose") != std::string::npos) {
            primaryTexs.push_back(texPath);
        }
        primaryTexs.push_back("assets/models/avatar_tpose.jpg");
        primaryTexs.push_back("assets/models/avatar_tpose.png");
        primaryTexs.push_back("assets/models/avatar_tpose.jpeg");
        candidates.push_back({ primaryObj, primaryTexs });

        // 2. Ruta personalizada solicitada (si es distinta al primario y al fallback)
        if (!objPath.empty() && objPath != primaryObj && objPath != fallbackObj) {
            candidates.push_back({ objPath, { texPath } });
        }

        // 3. Fallback a assets/models/3DModel.obj y su textura
        std::vector<std::string> fallbackTexs = {
            "assets/models/3DModel.jpg",
            "assets/models/3DModel.png"
        };
        if (!texPath.empty() && texPath != "assets/models/3DModel.jpg") {
            fallbackTexs.push_back(texPath);
        }
        candidates.push_back({ fallbackObj, fallbackTexs });
    } else {
        std::vector<std::string> texs;
        if (!texPath.empty()) texs.push_back(texPath);
        size_t dot = objPath.rfind('.');
        if (dot != std::string::npos) {
            std::string stem = objPath.substr(0, dot);
            texs.push_back(stem + ".jpg");
            texs.push_back(stem + ".png");
            texs.push_back(stem + ".jpeg");
        }
        candidates.push_back({ objPath, texs });
    }

    std::ifstream file;
    std::string resolvedObjPath;
    std::vector<std::string> selectedTexCandidates;

    const char* pathPrefixes[] = {"", "../", "../../", "GemeloDigital_CG2026/"};

    for (size_t c = 0; c < candidates.size(); ++c) {
        const auto& cand = candidates[c];
        for (const char* pre : pathPrefixes) {
            std::string tryPath = std::string(pre) + cand.obj;
            file.open(tryPath);
            if (file.is_open()) {
                resolvedObjPath = tryPath;
                selectedTexCandidates = cand.textures;
                if (usePrimaryAvatarFallbacks && c > 0) {
                    std::cout << "[Scene] assets/models/avatar_tpose.obj no encontrado; usando fallback: "
                              << resolvedObjPath << std::endl;
                }
                break;
            }
        }
        if (file.is_open()) break;
    }

    if (!file.is_open()) {
        std::cerr << "[Scene] ERROR abriendo modelo OBJ: " << objPath << std::endl;
        return false;
    }

    if (target.VAO != 0) { glDeleteVertexArrays(1, &target.VAO); target.VAO = 0; }
    if (target.VBO != 0) { glDeleteBuffers(1, &target.VBO); target.VBO = 0; }
    if (target.textureID != 0) { glDeleteTextures(1, &target.textureID); target.textureID = 0; }
    target.loaded = false;
    target.vertexCount = 0;
    target.sourcePath.clear();
    target.rawVertices.clear();

    struct FaceCorner { int vi = -1, ti = -1, ni = -1; };

    std::vector<glm::vec3> positions, normals;
    std::vector<glm::vec2> uvs;
    std::vector<FaceCorner> triCorners;
    positions.reserve(60000);
    normals.reserve(130000);
    uvs.reserve(65000);
    triCorners.reserve(330000);

    auto resolveIdx = [](int idx, size_t count) -> int {
        if (idx > 0 && idx <= (int)count) return idx - 1;
        if (idx < 0 && -idx <= (int)count) return (int)count + idx;
        return -1;
    };

    auto parseCorner = [&](const std::string& tok) -> FaceCorner {
        int vi = 0, ti = 0, ni = 0;
        size_t s1 = tok.find('/');
        if (s1 == std::string::npos) {
            vi = std::stoi(tok);
        } else {
            if (s1 > 0) vi = std::stoi(tok.substr(0, s1));
            size_t s2 = tok.find('/', s1 + 1);
            if (s2 == std::string::npos) {
                if (s1 + 1 < tok.size()) ti = std::stoi(tok.substr(s1 + 1));
            } else {
                if (s2 > s1 + 1) ti = std::stoi(tok.substr(s1 + 1, s2 - s1 - 1));
                if (s2 + 1 < tok.size()) ni = std::stoi(tok.substr(s2 + 1));
            }
        }
        return {
            resolveIdx(vi, positions.size()),
            resolveIdx(ti, uvs.size()),
            resolveIdx(ni, normals.size())
        };
    };

    std::string line;
    std::vector<std::string> faceTokens;
    faceTokens.reserve(8);

    while (std::getline(file, line)) {
        if (line.size() < 2) continue;
        if (line[0] == 'v' && line[1] == ' ') {
            std::istringstream ss(line.c_str() + 2);
            glm::vec3 p(0.0f);
            if (ss >> p.x >> p.y >> p.z) positions.push_back(p);
        } else if (line[0] == 'v' && line[1] == 'n' && (line.size() > 2 && line[2] == ' ')) {
            std::istringstream ss(line.c_str() + 3);
            glm::vec3 n(0.0f, 1.0f, 0.0f);
            if (ss >> n.x >> n.y >> n.z) normals.push_back(n);
        } else if (line[0] == 'v' && line[1] == 't' && (line.size() > 2 && line[2] == ' ')) {
            std::istringstream ss(line.c_str() + 3);
            glm::vec2 t(0.0f);
            if (ss >> t.x >> t.y) uvs.push_back(t);
        } else if (line[0] == 'f' && line[1] == ' ') {
            faceTokens.clear();
            std::istringstream ss(line.c_str() + 2);
            std::string tok;
            while (ss >> tok) faceTokens.push_back(tok);
            for (size_t i = 1; i + 1 < faceTokens.size(); ++i) {
                triCorners.push_back(parseCorner(faceTokens[0]));
                triCorners.push_back(parseCorner(faceTokens[i]));
                triCorners.push_back(parseCorner(faceTokens[i + 1]));
            }
        }
    }

    if (positions.empty() || triCorners.empty()) {
        std::cerr << "[Scene] ERROR: OBJ sin geometria valida: " << resolvedObjPath << std::endl;
        return false;
    }

    // 1. Calcular bounding box de los vertices referenciados
    auto computeBounds = [&](glm::vec3& outMin, glm::vec3& outMax) {
        outMin = glm::vec3(std::numeric_limits<float>::max());
        outMax = glm::vec3(-std::numeric_limits<float>::max());
        for (const auto& fc : triCorners) {
            if (fc.vi >= 0) {
                outMin = glm::min(outMin, positions[fc.vi]);
                outMax = glm::max(outMax, positions[fc.vi]);
            }
        }
    };

    glm::vec3 minP, maxP;
    computeBounds(minP, maxP);
    glm::vec3 span = maxP - minP;

    // 2. Si el modelo viene acostado (eje Z arriba en lugar de Y), rotar -90 deg en X para dejarlo de pie mirando a +Z
    bool rotatedZUp = false;
    if (span.z > span.y && span.z > span.x) {
        rotatedZUp = true;
        for (auto& p : positions) {
            p = glm::vec3(p.x, p.z, -p.y);
        }
        for (auto& n : normals) {
            n = glm::vec3(n.x, n.z, -n.y);
        }
        computeBounds(minP, maxP);
        span = maxP - minP;
    }

    // 3. Normalizar vertices: centrado en X/Z, pies en Y=0.0f y altura total = 1.72f m
    const float targetHeight = 1.72f;
    float centerX = 0.5f * (minP.x + maxP.x);
    float centerZ = 0.5f * (minP.z + maxP.z);
    float minY    = minP.y;
    float height  = maxP.y - minP.y;
    float normScale = (height > 1e-5f) ? (targetHeight / height) : 1.0f;

    for (auto& p : positions) {
        p.x = (p.x - centerX) * normScale;
        p.y = (p.y - minY)    * normScale;
        p.z = (p.z - centerZ) * normScale;
    }

    // Recalcular bounds normalizados para diagnostico y detectar eje frontal real del modelo
    glm::vec3 normMin, normMax;
    computeBounds(normMin, normMax);
    glm::vec3 normSpan = normMax - normMin;
    // Si el ancho de hombros (span.z) supera al espesor (span.x), el rostro mira a +X y los lados estan en Z
    target.facesX = (normSpan.z > normSpan.x);

    // 4. Construir buffer intercalado (pos[3], normal[3], uv[2], jointWeights[4], headKnee[2]) = 14 floats
    auto smoothstepF = [](float edge0, float edge1, float val) -> float {
        float t = std::clamp((val - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };

    std::vector<float> interleaved;
    interleaved.reserve(triCorners.size() * 22);
    const auto rigBind = ScanRig::bind(target.facesX);
    target.rawVertices.reserve(triCorners.size());

    for (size_t i = 0; i + 2 < triCorners.size(); i += 3) {
        const FaceCorner& c0 = triCorners[i];
        const FaceCorner& c1 = triCorners[i + 1];
        const FaceCorner& c2 = triCorners[i + 2];

        glm::vec3 p0 = (c0.vi >= 0) ? positions[c0.vi] : glm::vec3(0.0f);
        glm::vec3 p1 = (c1.vi >= 0) ? positions[c1.vi] : glm::vec3(0.0f);
        glm::vec3 p2 = (c2.vi >= 0) ? positions[c2.vi] : glm::vec3(0.0f);

        glm::vec3 faceN = glm::cross(p1 - p0, p2 - p0);
        float fnLen = glm::length(faceN);
        faceN = (fnLen > 1e-6f) ? (faceN / fnLen) : glm::vec3(0.0f, 1.0f, 0.0f);

        const FaceCorner tri[3] = { c0, c1, c2 };
        const glm::vec3 pts[3]  = { p0, p1, p2 };
        for (int k = 0; k < 3; ++k) {
            glm::vec3 n = faceN;
            if (tri[k].ni >= 0) {
                glm::vec3 vn = normals[tri[k].ni];
                float len = glm::length(vn);
                if (len > 1e-6f) n = vn / len;
            }
            glm::vec2 t = (tri[k].ti >= 0) ? uvs[tri[k].ti] : glm::vec2(0.0f);

            // Coordenada lateral real: si mira a +X, derecha=+Z / izquierda=-Z; si mira a +Z, derecha=-X / izquierda=+X
            const float lat = target.facesX ? (-pts[k].z) : pts[k].x; // negativo = derecha, positivo = izquierda
            const float vy  = pts[k].y;

            // Piernas: limite superior y < 0.78 (transicion suave [0.64..0.78] para no estirar la entrepierna)
            float legBand   = 1.0f - smoothstepF(0.64f, 0.78f, vy);
            float rightMask = 1.0f - smoothstepF(-0.03f, 0.03f, lat);
            float leftMask  = smoothstepF(-0.03f, 0.03f, lat);
            float wLegR     = legBand * rightMask;
            float wLegL     = legBand * leftMask;
            float wKnee     = 1.0f - smoothstepF(0.36f, 0.46f, vy); // rodilla en y = 0.45

            // Brazos: transicion suave y estrecha en la union del hombro (|lat| in [0.15..0.21]) y rigida (1.0) hacia la mano
            float armYBand  = smoothstepF(0.66f, 0.74f, vy) * (1.0f - smoothstepF(1.40f, 1.48f, vy));
            float wArmR     = armYBand * (1.0f - smoothstepF(-0.21f, -0.15f, lat));
            float wArmL     = armYBand * smoothstepF(0.15f, 0.21f, lat);

            // Evitar arrastre de piernas sobre las manos/brazos bajos
            float armSuppress = 1.0f - std::max(wArmR, wArmL);
            wLegR *= armSuppress;
            wLegL *= armSuppress;

            // Cabeza: y > 1.48, transicion suave en cuello [1.43..1.53]
            float wHead = smoothstepF(1.43f, 1.53f, vy);

            interleaved.push_back(pts[k].x);
            interleaved.push_back(pts[k].y);
            interleaved.push_back(pts[k].z);
            interleaved.push_back(n.x);
            interleaved.push_back(n.y);
            interleaved.push_back(n.z);
            interleaved.push_back(t.x);
            interleaved.push_back(t.y);
            interleaved.push_back(wLegR);
            interleaved.push_back(wLegL);
            interleaved.push_back(wArmR);
            interleaved.push_back(wArmL);
            interleaved.push_back(wHead);
            interleaved.push_back(wKnee);
            const auto binding = ScanRig::weights(pts[k], target.facesX, rigBind);
            interleaved.insert(interleaved.end(), binding.joints.begin(), binding.joints.end());
            interleaved.insert(interleaved.end(), binding.weights.begin(), binding.weights.end());
            target.rawVertices.push_back(pts[k]);
        }
    }

    if (interleaved.empty()) return false;

    const GLsizei stride = 22 * sizeof(float);
    glGenVertexArrays(1, &target.VAO);
    glGenBuffers(1, &target.VBO);
    glBindVertexArray(target.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, target.VBO);
    glBufferData(GL_ARRAY_BUFFER, interleaved.size() * sizeof(float), interleaved.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, stride, (void*)(12 * sizeof(float)));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, stride, (void*)(14 * sizeof(float)));
    glEnableVertexAttribArray(5);
    glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, stride, (void*)(18 * sizeof(float)));
    glEnableVertexAttribArray(6);
    target.vertexCount = (int)interleaved.size() / 22;

    int w = 0, h = 0, ch = 0;
    stbi_set_flip_vertically_on_load(true);
    std::string resolvedTexPath;
    unsigned char* data = nullptr;
    for (const auto& tCand : selectedTexCandidates) {
        if (tCand.empty()) continue;
        for (const char* pre : pathPrefixes) {
            resolvedTexPath = std::string(pre) + tCand;
            data = stbi_load(resolvedTexPath.c_str(), &w, &h, &ch, 0);
            if (data) break;
        }
        if (data) break;
    }
    if (data) {
        glGenTextures(1, &target.textureID);
        glBindTexture(GL_TEXTURE_2D, target.textureID);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        GLenum fmt = (ch == 4) ? GL_RGBA : ((ch == 1) ? GL_RED : GL_RGB);
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data);
    } else {
        std::cerr << "[Scene] ADVERTENCIA: No se pudo cargar textura OBJ para: " << resolvedObjPath << std::endl;
    }

    target.sourcePath = resolvedObjPath;
    target.position = glm::vec3(0.0f);
    target.rotationDeg = glm::vec3(0.0f);
    target.scale = glm::vec3(1.0f);
    target.walkPhase = 0.0f;
    target.walkAmp = 0.0f;
    target.visible = true;
    target.loaded = true;
    std::cout << "[Scene] Modelo OBJ cargado: " << resolvedObjPath
              << " (" << target.vertexCount << " vertices)"
              << " | BBox norm: X[" << normMin.x << ", " << normMax.x << "]"
              << " Y[" << normMin.y << ", " << normMax.y << "]"
              << " Z[" << normMin.z << ", " << normMax.z << "]"
              << " | Z-up rotado: " << (rotatedZUp ? "SI" : "NO")
              << " | Textura: " << (data ? resolvedTexPath : "NINGUNA")
              << " (ID=" << target.textureID << ")" << std::endl;
    return true;
}

bool Scene::loadCustomOBJ(const std::string& objPath, const std::string& texPath) {
    return loadOBJIntoMesh(customOBJ, objPath, texPath, true);
}

bool Scene::loadCustomOBJ2(const std::string& objPath, const std::string& texPath) {
    return loadOBJIntoMesh(customOBJ2, objPath, texPath, false);
}

void Scene::render(const Shader& shader, int selectedId) const {
    shader.setInt("uIsMouthPart", 0);
    shader.setInt("useTexture", 0);
    shader.setInt("uMaterialType", 0);
    shader.setFloat("uAlpha", 1.0f);
    shader.setVec2("uUVScale", glm::vec2(1.0f, 1.0f));
    shader.setFloat("specularStrength", 0.06f);
    shader.setFloat("shininess", 20.0f);
    glDisable(GL_BLEND);
    glBindVertexArray(cubeVAO);

    auto drawSceneObj = [&](const SceneObject& obj) {
        shader.setMat4("model", obj.getModelMatrix());
        shader.setInt("uMaterialType", obj.materialType);
        shader.setFloat("uAlpha", obj.alpha);
        shader.setVec2("uUVScale", obj.uvScale);
        glm::vec3 col = (obj.id == selectedId)
            ? glm::mix(obj.color, glm::vec3(1.0f, 0.85f, 0.2f), 0.35f)
            : obj.color;
        shader.setVec3("objectColor", col);
        if (obj.textureID != 0) {
            shader.setInt("useTexture", 1);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, obj.textureID);
            shader.setInt("diffuseTex", 0);
        } else {
            shader.setInt("useTexture", 0);
        }
        glDrawArrays(GL_TRIANGLES, 0, 36);
    };

    // Pase 1: Objetos opacos
    for (const auto& obj : objects) {
        if (!obj.active || obj.alpha < 0.99f) continue;
        drawSceneObj(obj);
    }
    shader.setInt("useTexture", 0);
    shader.setFloat("uAlpha", 1.0f);
    shader.setVec2("uUVScale", glm::vec2(1.0f, 1.0f));
    shader.setBool("uAnimateAvatar", false);

    auto drawCustomAvatar = [&](const LoadedOBJMesh& mesh) {
        if (!mesh.loaded || !mesh.visible) return;
        shader.setBool("uAnimateAvatar", true);
        shader.setBool("uUseScanRig", mesh.useRig);
        if (mesh.useRig) shader.setMat4Array("uBones[0]", mesh.bones.data(), ScanRig::count);
        shader.setInt("uViseme", mesh.viseme);
        shader.setFloat("uVisemeWeight", mesh.visemeWeight);
        shader.setBool("uMeshFacesX", mesh.facesX);
        shader.setFloat("uWalkPhase", mesh.walkPhase);
        shader.setFloat("uWalkAmp", mesh.walkAmp);
        shader.setInt("uMaterialType", 4);
        shader.setFloat("uAlpha", 1.0f);
        shader.setFloat("specularStrength", 0.03f);
        shader.setFloat("shininess", 8.0f);
        glm::mat4 m(1.0f);
        m = glm::translate(m, mesh.position);
        m = glm::rotate(m, glm::radians(mesh.rotationDeg.y), glm::vec3(0, 1, 0));
        m = glm::rotate(m, glm::radians(mesh.rotationDeg.x), glm::vec3(1, 0, 0));
        m = glm::rotate(m, glm::radians(mesh.rotationDeg.z), glm::vec3(0, 0, 1));
        m = glm::scale(m, mesh.scale);
        shader.setMat4("model", m);
        shader.setVec3("objectColor", glm::vec3(1.0f));
        if (mesh.textureID != 0) {
            shader.setInt("useTexture", 1);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, mesh.textureID);
            shader.setInt("diffuseTex", 0);
        } else {
            shader.setInt("useTexture", 0);
        }
        glBindVertexArray(mesh.VAO);
        glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
        shader.setBool("uAnimateAvatar", false);
        shader.setBool("uUseScanRig", false);
        shader.setInt("useTexture", 0);
        shader.setInt("uMaterialType", 0);
        shader.setFloat("specularStrength", 0.06f);
        shader.setFloat("shininess", 20.0f);
    };

    drawCustomAvatar(customOBJ);
    drawCustomAvatar(customOBJ2);

    // Pase 2: Panos de vidrio semitransparentes (Mampara de Vidrio y Ventana de cierre Oeste)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBindVertexArray(cubeVAO);
    for (const auto& obj : objects) {
        if (!obj.active || obj.alpha >= 0.99f) continue;
        drawSceneObj(obj);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    shader.setFloat("uAlpha", 1.0f);
    shader.setInt("useTexture", 0);
    shader.setInt("uMaterialType", 0);
}

void Scene::renderDepth(const Shader& depthShader) const {
    depthShader.setBool("uAnimateAvatar", false);
    glBindVertexArray(cubeVAO);
    for (const auto& obj : objects) {
        if (!obj.active || obj.alpha < 0.99f) continue;
        // Omitir el techo cerrado del pasillo en el mapa de sombras direccionales para mantener iluminacion interior limpia
        if (obj.name == "Techo_Pasillo_Piso3") continue;
        depthShader.setMat4("model", obj.getModelMatrix());
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    auto drawCustomAvatarDepth = [&](const LoadedOBJMesh& mesh) {
        if (!mesh.loaded || !mesh.visible) return;
        depthShader.setBool("uAnimateAvatar", true);
        depthShader.setBool("uUseScanRig", mesh.useRig);
        if (mesh.useRig) depthShader.setMat4Array("uBones[0]", mesh.bones.data(), ScanRig::count);
        depthShader.setInt("uViseme", mesh.viseme);
        depthShader.setFloat("uVisemeWeight", mesh.visemeWeight);
        depthShader.setBool("uMeshFacesX", mesh.facesX);
        depthShader.setFloat("uWalkPhase", mesh.walkPhase);
        depthShader.setFloat("uWalkAmp", mesh.walkAmp);
        glm::mat4 m(1.0f);
        m = glm::translate(m, mesh.position);
        m = glm::rotate(m, glm::radians(mesh.rotationDeg.y), glm::vec3(0, 1, 0));
        m = glm::rotate(m, glm::radians(mesh.rotationDeg.x), glm::vec3(1, 0, 0));
        m = glm::rotate(m, glm::radians(mesh.rotationDeg.z), glm::vec3(0, 0, 1));
        m = glm::scale(m, mesh.scale);
        depthShader.setMat4("model", m);
        glBindVertexArray(mesh.VAO);
        glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
        depthShader.setBool("uAnimateAvatar", false);
        depthShader.setBool("uUseScanRig", false);
    };

    drawCustomAvatarDepth(customOBJ);
    drawCustomAvatarDepth(customOBJ2);
}

void Scene::renderDebugNormals(const Shader& lineShader, unsigned int lineVAO, unsigned int lineVBO) const {
    std::vector<glm::vec3> lines;
    for (const auto& obj : objects) {
        if (!obj.active) continue;
        glm::mat4 M = obj.getModelMatrix();
        glm::mat3 N = glm::mat3(glm::transpose(glm::inverse(M)));
        glm::vec3 dirs[6] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        for (int i = 0; i < 6; ++i) {
            glm::vec3 p = glm::vec3(M * glm::vec4(dirs[i] * 0.5f, 1.0f));
            glm::vec3 n = glm::normalize(N * dirs[i]);
            lines.push_back(p);
            lines.push_back(p + n * 0.45f);
        }
    }
    if (lines.empty()) return;
    lineShader.use();
    lineShader.setVec3("lineColor", glm::vec3(0.1f, 0.9f, 1.0f));
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glBufferData(GL_ARRAY_BUFFER, lines.size() * sizeof(glm::vec3), lines.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, (GLsizei)lines.size());
}

void Scene::renderDebugTangents(const Shader& lineShader, unsigned int lineVAO,
                                unsigned int lineVBO, int selectedId) const {
    const auto selected = std::find_if(objects.begin(), objects.end(), [&](const SceneObject& o) {
        return o.active && o.id == selectedId;
    });
    if (selected == objects.end()) return;
    const glm::mat4 model = selected->getModelMatrix();
    std::vector<glm::vec3> lines;
    for (size_t i = 0; i + 2 < unitCubeVertices.size(); i += 3) {
        const auto e1 = unitCubeVertices[i + 1] - unitCubeVertices[i];
        const auto e2 = unitCubeVertices[i + 2] - unitCubeVertices[i];
        const auto uv1 = unitCubeUVs[i + 1] - unitCubeUVs[i];
        const auto uv2 = unitCubeUVs[i + 2] - unitCubeUVs[i];
        const float det = uv1.x * uv2.y - uv1.y * uv2.x;
        if (std::abs(det) < 1e-6f) continue;
        const auto tangent = glm::mat3(model) * ((e1 * uv2.y - e2 * uv1.y) / det);
        if (glm::length(tangent) < 1e-6f) continue;
        const auto center = (unitCubeVertices[i] + unitCubeVertices[i + 1] + unitCubeVertices[i + 2]) / 3.0f;
        const auto point = glm::vec3(model * glm::vec4(center, 1.0f));
        const auto normal = glm::normalize(glm::mat3(glm::transpose(glm::inverse(model))) * unitCubeNormals[i]);
        lines.push_back(point + normal * 0.02f);
        lines.push_back(lines.back() + glm::normalize(tangent) * 0.65f);
    }
    if (lines.empty()) return;
    lineShader.use();
    lineShader.setVec3("lineColor", {1.0f, 0.45f, 0.1f});
    glBindVertexArray(lineVAO);
    glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glBufferData(GL_ARRAY_BUFFER, lines.size() * sizeof(glm::vec3), lines.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_LINES, 0, (GLsizei)lines.size());
}

bool Scene::checkCollision(const AABB& box, int ignoreId) const {
    for (const auto& obj : objects) {
        if (!obj.active || !obj.isCollider || obj.id == ignoreId) continue;
        if (box.intersects(obj.getWorldAABB())) return true;
    }
    return false;
}

float Scene::sampleFloorHeight(float x, float z, float refY) const {
    bool found = false;
    float bestTopY = refY;

    for (const auto& obj : objects) {
        if (!obj.active || obj.isCollider || obj.materialType != 1) continue;
        float halfX = std::abs(obj.scale.x) * 0.5f + 0.08f;
        float halfZ = std::abs(obj.scale.z) * 0.5f + 0.08f;
        if (x < obj.position.x - halfX || x > obj.position.x + halfX ||
            z < obj.position.z - halfZ || z > obj.position.z + halfZ) {
            continue;
        }
        float topY = obj.position.y + std::abs(obj.scale.y) * 0.5f;
        if (topY < refY - 0.85f || topY > refY + 0.85f) continue;

        if (!found || topY > bestTopY) {
            bestTopY = topY;
            found = true;
        }
    }
    return found ? bestTopY : refY;
}

int Scene::addDynamicObstacle(const std::string& name, const glm::vec3& pos, const glm::vec3& scale) {
    SceneObject o;
    o.id = (int)objects.size() + 1;
    o.name = name;
    o.roomTag = "Dinamico";
    o.position = pos;
    o.scale = scale;
    o.color = {0.9f, 0.2f, 0.1f};
    o.isCollider = true;
    o.isDynamicObstacle = true;
    o.active = true;
    objects.push_back(o);
    return o.id;
}

void Scene::setObstacleActive(const std::string& name, bool state) {
    for (auto& obj : objects) {
        if (obj.name == name) obj.active = state;
        if (name == "Obstaculo_Incendio_LabA" && obj.name.find("Foco_Incendio_LabA_") == 0) {
            obj.active = state;
        }
    }
}
