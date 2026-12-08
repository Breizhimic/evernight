#version 330

// Pierre : maillage en coordonnées monde (normales de facettes).
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 worldPos;
out vec3 worldNormal;
out vec4 tint;

void main() {
    worldPos = vec3(matModel * vec4(vertexPosition, 1.0));
    worldNormal = mat3(matModel) * vertexNormal;
    tint = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
