#define GLFW_INCLUDE_NONE
#define SDL_MAIN_HANDLED

#include <SDL2/SDL.h>
#include <glad/glad.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <functional>

#include <iostream>
#include <vector>
#include <cmath>


/* =========================
   SHADERS
   ========================= */

const char* vertexShaderSrc = R"(#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

uniform mat4 MVP;
uniform mat4 M;
uniform mat3 NormalMatrix;

out vec3 FragPos;
out vec3 Normal;

void main()
{
    FragPos = vec3(M * vec4(aPos,1.0));
    Normal = normalize(NormalMatrix * aNormal);
    gl_Position = MVP * vec4(aPos,1.0);
}
)";

const char* fragmentShaderSrc = R"(#version 330 core
struct Light {
    vec3 position;
    vec3 direction;
    vec3 color;
    float cutoff;      // Pour les spots (cosinus de l'angle max)
    bool isSpot;       // true = spot, false = lumière ponctuelle
    bool enabled;
};

uniform Light lights[3];
uniform vec3 viewPos;

uniform vec3 Ka;      // Coefficient ambiant
uniform vec3 Kd;      // Coefficient diffus
uniform vec3 Ks;      // Coefficient spéculaire
uniform float shininess;

in vec3 FragPos;
in vec3 Normal;

out vec4 FragColor;

void main() {
    vec3 N = normalize(Normal);
    vec3 V = normalize(viewPos - FragPos);
    vec3 result = vec3(0.0);

    // Lumière ambiante globale (toujours appliquée)
    vec3 ambient = Ka * vec3(0.3, 0.3, 0.3); // Éclairage ambiant de base

    for(int i = 0; i < 3; i++) {
        if(!lights[i].enabled) continue;

        vec3 L;
        float attenuation = 1.0;

        // Calcul de la direction de la lumière
        if(lights[i].isSpot) {
            L = normalize(lights[i].position - FragPos);
            // Atténuation pour les spots (distance + angle)
            float distance = length(lights[i].position - FragPos);
            attenuation = 1.0 / (1.0 + 0.1 * distance + 0.01 * distance * distance);

            // Calcul de l'angle pour le spot
            float theta = dot(normalize(-L), normalize(lights[i].direction));
            float epsilon = lights[i].cutoff - 0.1;
            float intensity = clamp((theta - epsilon) / (lights[i].cutoff - epsilon), 0.0, 1.0);
            attenuation *= intensity;
        } else {
            // Lumière ponctuelle (pas de direction, atténuation seulement)
            L = normalize(lights[i].position - FragPos);
            float distance = length(lights[i].position - FragPos);
            attenuation = 1.0 / (1.0 + 0.1 * distance + 0.01 * distance * distance);
        }

        // Diffusion et spécularité (Blinn-Phong)
        float diff = max(dot(N, L), 0.0);
        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), shininess);

        // Contribution de la lumière courante
        result += lights[i].color * attenuation * (
            Kd * diff +
            Ks * spec
        );
    }

    // Ajout de la composante ambiante
    FragColor = vec4(ambient + result, 1.0);
}
)";

/* =========================
   OUTILS SHADER
   ========================= */

GLuint compileShader(GLenum type, const char* src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s,1,&src,nullptr);
    glCompileShader(s);
    return s;
}

GLuint createProgram()
{
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertexShaderSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentShaderSrc);

    GLuint p = glCreateProgram();
    glAttachShader(p,vs);
    glAttachShader(p,fs);
    glLinkProgram(p);

    GLint success;
    char infoLog[512];
    glGetProgramiv(p, GL_LINK_STATUS, &success);
    if(!success){
        glGetProgramInfoLog(p, 512, nullptr, infoLog);
        std::cerr << "Shader Program Link Error: " << infoLog << std::endl;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

/* =========================
   CAMERA FPS
   ========================= */

glm::vec3 camPos(0,1.5,5);
float yaw = -90.f, pitch = 0.f;
float speed = 5.f;

glm::vec3 front()
{
    return glm::normalize(glm::vec3(
        cos(glm::radians(yaw))*cos(glm::radians(pitch)),
        sin(glm::radians(pitch)),
        sin(glm::radians(yaw))*cos(glm::radians(pitch))
    ));
}

/* =========================
   GEOMETRIE SIMPLE
   ========================= */

struct Mesh {
    GLuint vao,vbo;
    int count;
};

Mesh makeCylinder(float radius = 0.5f, float height = 2.0f, int sectors = 32) {
    std::vector<float> vertices;
    for (int i = 0; i < sectors; ++i) {
        float theta1 = 2.0f * 3.14f * i / sectors;
        float theta2 = 2.0f * 3.14f * (i + 1) / sectors;
        float x1 = radius * cos(theta1), z1 = radius * sin(theta1);
        float x2 = radius * cos(theta2), z2 = radius * sin(theta2);

        // Normales (approximatives pour simplifier)
        float nx1 = x1, nz1 = z1;
        float nx2 = x2, nz2 = z2;
        float len = sqrt(nx1 * nx1 + nz1 * nz1);
        nx1 /= len; nz1 /= len;
        nx2 /= len; nz2 /= len;

        // Côté du cylindre (2 triangles par secteur)
        vertices.insert(vertices.end(), {
            x1, 0.0f, z1, nx1, 0.0f, nz1,  // Bas 1
            x2, 0.0f, z2, nx2, 0.0f, nz2,  // Bas 2
            x1, height, z1, nx1, 0.0f, nz1, // Haut 1

            x1, height, z1, nx1, 0.0f, nz1, // Haut 1
            x2, 0.0f, z2, nx2, 0.0f, nz2,   // Bas 2
            x2, height, z2, nx2, 0.0f, nz2  // Haut 2
        });
    }
    // Ajout des bases supérieure et inférieure (optionnel)
    // ...

    Mesh m;
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    m.count = vertices.size() / 6;
    return m;
}

void drawScene(GLuint prog, std::function<void(glm::mat4)> drawFunc) {
    // Sol (grand cube plat)
    glm::mat4 M = glm::scale(glm::mat4(1), glm::vec3(20.0f, 0.1f, 20.0f));
    glUniform3f(glGetUniformLocation(prog, "Ka"), 0.2f, 0.2f, 0.2f);
    glUniform3f(glGetUniformLocation(prog, "Kd"), 0.4f, 0.4f, 0.4f);
    glUniform3f(glGetUniformLocation(prog, "Ks"), 0.1f, 0.1f, 0.1f);
    drawFunc(M);

    // Murs (4 cubes fins)
    M = glm::translate(glm::mat4(1), glm::vec3(0, 5.0f, -10.0f))
        * glm::scale(glm::mat4(1), glm::vec3(20.0f, 10.0f, 0.2f));
    drawFunc(M);

    M = glm::translate(glm::mat4(1), glm::vec3(0, 5.0f, 10.0f))
        * glm::scale(glm::mat4(1), glm::vec3(20.0f, 10.0f, 0.2f));
    drawFunc(M);

    M = glm::translate(glm::mat4(1), glm::vec3(-10.0f, 5.0f, 0))
        * glm::rotate(glm::mat4(1), glm::radians(90.0f), glm::vec3(0, 1, 0))
        * glm::scale(glm::mat4(1), glm::vec3(20.0f, 10.0f, 0.2f));
    drawFunc(M);

    M = glm::translate(glm::mat4(1), glm::vec3(10.0f, 5.0f, 0))
        * glm::rotate(glm::mat4(1), glm::radians(90.0f), glm::vec3(0, 1, 0))
        * glm::scale(glm::mat4(1), glm::vec3(20.0f, 10.0f, 0.2f));
    drawFunc(M);
}




Mesh makeCube()
{
    float v[] = {
        // pos            // normals
        // face avant
        -0.5,-0.5, 0.5, 0,0,1,
         0.5,-0.5, 0.5, 0,0,1,
         0.5, 0.5, 0.5, 0,0,1,
         0.5, 0.5, 0.5, 0,0,1,
        -0.5, 0.5, 0.5, 0,0,1,
        -0.5,-0.5, 0.5, 0,0,1,

        // face arrière
        -0.5,-0.5,-0.5, 0,0,-1,
        -0.5, 0.5,-0.5, 0,0,-1,
         0.5, 0.5,-0.5, 0,0,-1,
         0.5, 0.5,-0.5, 0,0,-1,
         0.5,-0.5,-0.5, 0,0,-1,
        -0.5,-0.5,-0.5, 0,0,-1,

        // face gauche
        -0.5,-0.5,-0.5, -1,0,0,
        -0.5,-0.5, 0.5, -1,0,0,
        -0.5, 0.5, 0.5, -1,0,0,
        -0.5, 0.5, 0.5, -1,0,0,
        -0.5, 0.5,-0.5, -1,0,0,
        -0.5,-0.5,-0.5, -1,0,0,

        // face droite
         0.5,-0.5,-0.5, 1,0,0,
         0.5, 0.5,-0.5, 1,0,0,
         0.5, 0.5, 0.5, 1,0,0,
         0.5, 0.5, 0.5, 1,0,0,
         0.5,-0.5, 0.5, 1,0,0,
         0.5,-0.5,-0.5, 1,0,0,

        // face haut
        -0.5, 0.5,-0.5, 0,1,0,
        -0.5, 0.5, 0.5, 0,1,0,
         0.5, 0.5, 0.5, 0,1,0,
         0.5, 0.5, 0.5, 0,1,0,
         0.5, 0.5,-0.5, 0,1,0,
        -0.5, 0.5,-0.5, 0,1,0,

        // face bas
        -0.5,-0.5,-0.5, 0,-1,0,
         0.5,-0.5,-0.5, 0,-1,0,
         0.5,-0.5, 0.5, 0,-1,0,
         0.5,-0.5, 0.5, 0,-1,0,
        -0.5,-0.5, 0.5, 0,-1,0,
        -0.5,-0.5,-0.5, 0,-1,0
    };

    Mesh m;
    glGenVertexArrays(1,&m.vao);
    glGenBuffers(1,&m.vbo);

    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER,m.vbo);
    glBufferData(GL_ARRAY_BUFFER,sizeof(v),v,GL_STATIC_DRAW);

    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);

    m.count = 36; // **important**
    return m;
}

void drawMesh(const Mesh& m)
{
    glBindVertexArray(m.vao);
    glDrawArrays(GL_TRIANGLES,0,m.count);
}

/* =========================
   MAIN
   ========================= */

int main(int argc, char* argv[])
{
    SDL_Init(SDL_INIT_VIDEO);

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);

    SDL_Window* win = SDL_CreateWindow(
        "Bielle-Manivelle",
        SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        1280,720,
        SDL_WINDOW_OPENGL
    );
    SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN);
    bool fullscreen = true;


    SDL_GLContext ctx = SDL_GL_CreateContext(win);

    // 1. Charger GLAD **avant** toute fonction OpenGL
    if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    // 2. Activer le depth test
    glEnable(GL_DEPTH_TEST);

    // 3. Créer le shader program **après** GLAD
    GLuint prog = createProgram();

    // 4. Définir le viewport
    glViewport(0, 0, 1280, 720);

    
    Mesh cube = makeCube();
    Mesh cylinder = makeCylinder();
    /* ---- paramètres bielle ---- */
    float d = 2.0f;  // Longueur de la manivelle
    float l = 4.0f;  // Longueur de la bielle

    float alpha = 0.f;
    float omega = 1.f;
    bool rotate = false;

    bool lightsEnabled[3] = {true,true,true};

    bool run = true;
    Uint32 last = SDL_GetTicks();

    SDL_SetRelativeMouseMode(SDL_TRUE);
    while(run){
        Uint32 now = SDL_GetTicks();
        float dt = (now-last)/1000.f;
        last = now;

        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_QUIT) run=false;
            if(e.type==SDL_KEYDOWN){
                if(e.key.keysym.sym==SDLK_ESCAPE) run=false;
                if(e.key.keysym.sym==SDLK_e) rotate=!rotate;
                if(e.key.keysym.sym==SDLK_r) omega+=0.5f;
                if(e.key.keysym.sym==SDLK_f) omega-=0.5f;
                if(e.key.keysym.sym==SDLK_1) lightsEnabled[0]=!lightsEnabled[0];
                if(e.key.keysym.sym==SDLK_2) lightsEnabled[1]=!lightsEnabled[1];
                if(e.key.keysym.sym==SDLK_3) lightsEnabled[2]=!lightsEnabled[2];
                if(e.key.keysym.sym == SDLK_F11) {  // Nouvelle touche pour le plein écran
                    fullscreen = !fullscreen;
                    SDL_SetWindowFullscreen(win, fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
                }
            }
            if(e.type==SDL_MOUSEMOTION){
                yaw += e.motion.xrel*0.1f;
                pitch -= e.motion.yrel*0.1f;
                pitch = glm::clamp(pitch,-89.f,89.f);
            }
            if(e.type == SDL_WINDOWEVENT) {
                if(e.window.event == SDL_WINDOWEVENT_RESIZED) {
                    int width = e.window.data1;
                    int height = e.window.data2;
                    glViewport(0, 0, width, height);
                }
            }
        }

        const Uint8* k = SDL_GetKeyboardState(nullptr);
        glm::vec3 f = front();
        glm::vec3 right = glm::normalize(glm::cross(f,glm::vec3(0,1,0)));

        if(k[SDL_SCANCODE_Z]) camPos += f*speed*dt;
        if(k[SDL_SCANCODE_S]) camPos -= f*speed*dt;
        if(k[SDL_SCANCODE_Q]) camPos -= right*speed*dt;
        if(k[SDL_SCANCODE_D]) camPos += right*speed*dt;

        if(rotate) alpha += omega*dt;

        float sinBeta = -(d / l) * sin(alpha);
        sinBeta = glm::clamp(sinBeta, -1.0f, 1.0f);  // Évite les erreurs de calcul
        float beta = asin(sinBeta);
        float xB = d * cos(alpha) + l * cos(beta);  // Position du piston


        glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Calcul des matrices de vue et projection
        glm::mat4 V = glm::lookAt(camPos, camPos + front(), glm::vec3(0, 1, 0));
        glm::mat4 P = glm::perspective(glm::radians(70.f), 1280.f / 720.f, 0.1f, 100.f);

        glUseProgram(prog);
        glUniform3fv(glGetUniformLocation(prog, "viewPos"), 1, glm::value_ptr(camPos));

        // Configuration des 3 lumières
        for(int i = 0; i < 3; i++) {
            std::string b = "lights[" + std::to_string(i) + "]";
            glUniform1i(glGetUniformLocation(prog, (b + ".enabled").c_str()), lightsEnabled[i]);
            glUniform3f(glGetUniformLocation(prog, (b + ".color").c_str()), 1.0f, 1.0f, 1.0f);
        }

        // --- Lumière 0 : Spot lié à la caméra ---
        glUniform3fv(glGetUniformLocation(prog, "lights[0].position"), 1, glm::value_ptr(camPos));
        glUniform3fv(glGetUniformLocation(prog, "lights[0].direction"), 1, glm::value_ptr(front()));
        glUniform1i(glGetUniformLocation(prog, "lights[0].isSpot"), true);
        glUniform1f(glGetUniformLocation(prog, "lights[0].cutoff"), glm::cos(glm::radians(20.0f))); // Cône étroit

        // --- Lumière 1 : Spot lié à la bielle ---
        // Position : milieu de l'arbre (AB), légèrement au-dessus
        float midBielleX = d * cos(alpha) + 0.5f * l * cos(beta);
        float midBielleY = d * sin(alpha) + 0.5f * l * sin(beta);
        glm::vec3 bielleLightPos = glm::vec3(midBielleX-3, midBielleY + 2.5f, 0);
        glm::vec3 bielleLightDir = glm::normalize(glm::vec3(xB - midBielleX, -midBielleY, 0)); // Direction vers le piston
        glUniform3fv(glGetUniformLocation(prog, "lights[1].position"), 1, glm::value_ptr(bielleLightPos));
        glUniform3fv(glGetUniformLocation(prog, "lights[1].direction"), 1, glm::value_ptr(bielleLightDir));
        glUniform1i(glGetUniformLocation(prog, "lights[1].isSpot"), true);
        glUniform1f(glGetUniformLocation(prog, "lights[1].cutoff"), glm::cos(glm::radians(30.0f))); // Cône moyen

        // --- Lumière 2 : Lumière ponctuelle dans la salle ---
        glm::vec3 roomLightPos = glm::vec3(5.0f, 8.0f, 5.0f); // Position au plafond
        glUniform3fv(glGetUniformLocation(prog, "lights[2].position"), 1, glm::value_ptr(roomLightPos));
        glUniform3fv(glGetUniformLocation(prog, "lights[2].direction"), 1, glm::value_ptr(glm::vec3(0.0f, -1.0f, 0.0f))); // Direction vers le bas (inutilisée pour une lumière ponctuelle)
        glUniform1i(glGetUniformLocation(prog, "lights[2].isSpot"), false); // Lumière ponctuelle

        // Dessiner le décor industriel
        drawScene(prog, [&](glm::mat4 M) {
            glm::mat4 MVP = P * V * M;
            glUniformMatrix4fv(glGetUniformLocation(prog, "MVP"), 1, GL_FALSE, glm::value_ptr(MVP));
            glUniformMatrix4fv(glGetUniformLocation(prog, "M"), 1, GL_FALSE, glm::value_ptr(M));
            glm::mat3 N = glm::transpose(glm::inverse(glm::mat3(M)));
            glUniformMatrix3fv(glGetUniformLocation(prog, "NormalMatrix"), 1, GL_FALSE, glm::value_ptr(N));
            drawMesh(cube);
        });


        // Dessiner les piliers (uniquement aux coins de la pièce)
        glUniform3f(glGetUniformLocation(prog, "Ka"), 0.1f, 0.1f, 0.1f);
        glUniform3f(glGetUniformLocation(prog, "Kd"), 0.3f, 0.3f, 0.3f);
        glUniform3f(glGetUniformLocation(prog, "Ks"), 0.5f, 0.5f, 0.5f);

        // Positions des piliers uniquement aux coins
        glm::vec3 pilierPositions[] = {
            glm::vec3(-8.0f, 0.0f, -8.0f),  // Coin arrière-gauche
            glm::vec3(-8.0f, 0.0f, 8.0f),   // Coin avant-gauche
            glm::vec3(8.0f, 0.0f, -8.0f),   // Coin arrière-droit
            glm::vec3(8.0f, 0.0f, 8.0f)     // Coin avant-droit
        };

        for (const auto& position : pilierPositions) {
            glm::mat4 M = glm::translate(glm::mat4(1), position);
            glm::mat4 MVP = P * V * M;
            glUniformMatrix4fv(glGetUniformLocation(prog, "MVP"), 1, GL_FALSE, glm::value_ptr(MVP));
            glUniformMatrix4fv(glGetUniformLocation(prog, "M"), 1, GL_FALSE, glm::value_ptr(M));
            glm::mat3 N = glm::transpose(glm::inverse(glm::mat3(M)));
            glUniformMatrix3fv(glGetUniformLocation(prog, "NormalMatrix"), 1, GL_FALSE, glm::value_ptr(N));

            // Utilise un cylindre plus haut pour aller de haut en bas de la pièce
            drawMesh(makeCylinder(0.3f, 10.0f));
        }



        // Dessiner la bielle (matériau rouge métallique)
        glUniform3f(glGetUniformLocation(prog, "Ka"), 0.1f, 0.05f, 0.05f);  // Ambient rougeâtre
        glUniform3f(glGetUniformLocation(prog, "Kd"), 0.7f, 0.1f, 0.1f);  // Diffusion rouge
        glUniform3f(glGetUniformLocation(prog, "Ks"), 0.9f, 0.9f, 0.9f);  // Spécularité élevée
        glUniform1f(glGetUniformLocation(prog, "shininess"), 64.0f);

        auto draw = [&](glm::mat4 M) {
            glm::mat4 MVP = P * V * M;
            glUniformMatrix4fv(glGetUniformLocation(prog, "MVP"), 1, GL_FALSE, glm::value_ptr(MVP));
            glUniformMatrix4fv(glGetUniformLocation(prog, "M"), 1, GL_FALSE, glm::value_ptr(M));
            glm::mat3 N = glm::transpose(glm::inverse(glm::mat3(M)));
            glUniformMatrix3fv(glGetUniformLocation(prog, "NormalMatrix"), 1, GL_FALSE, glm::value_ptr(N));
            drawMesh(cube);
        };

    // Rail
    draw(
        glm::translate(glm::mat4(1), glm::vec3(0, 2.0f, 0))
        * glm::scale(glm::mat4(1), glm::vec3(d + l + 1.0f, 0.1f, 0.1f))
    );

    // Position de l'extrémité de la manivelle
    glm::vec3 manivelleEnd = glm::vec3(d * cos(alpha)-3, d * sin(alpha)+2.0f, 0);

    // Manivelle
    draw(
        glm::translate(glm::mat4(1), glm::vec3(-3, 2.0f, 0))
        * glm::rotate(glm::mat4(1), alpha, glm::vec3(0, 0, 1))
        * glm::translate(glm::mat4(1), glm::vec3(d/2.0f, 0, 0))
        * glm::scale(glm::mat4(1), glm::vec3(d, 0.1f, 0.1f))
    );

    // Bielle : attachée à l'extrémité de la manivelle et soulevée
    draw(
        glm::translate(glm::mat4(1), manivelleEnd)
        * glm::rotate(glm::mat4(1), beta, glm::vec3(0, 0, 1))
        * glm::translate(glm::mat4(1), glm::vec3(l/2.0f, 0, 0))
        * glm::scale(glm::mat4(1), glm::vec3(l, 0.1f, 0.1f))
    );

    // Piston : positionné en xB sur l'axe (Ox) et soulevé
    draw(
        glm::translate(glm::mat4(1), glm::vec3(xB-3, 2.0f, 0))
        * glm::scale(glm::mat4(1), glm::vec3(0.4f, 0.4f, 0.4f))
    );


        SDL_GL_SwapWindow(win);
    }

    SDL_Quit();
    return 0;
}
