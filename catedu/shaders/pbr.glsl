////////////////////////////////////////////////////////////////////////////////
@vs pbr_vs
uniform pbr_vs_params {
    mat4 viewproj;
    vec4 wind; // x has the seconds
};

in vec3 position;
in vec3 normal;
in vec2 uv;
in float vertex_surface;
// Per instance
in vec4 model_x;
in vec4 model_y;
in vec4 model_z;
in vec4 model_w;
in vec4 color_mul;
in float instance_surface;

out vec4 color;
out vec2 frag_uv;
out vec3 frag_normal;
out vec3 frag_world;
// The position in the model at its real size, which stays when it moves
out vec3 frag_local;
out float frag_surface;

void main() {
    mat4 model = mat4(model_x, model_y, model_z, model_w);
    vec4 world = model * vec4(position, 1.0);

    color = color_mul;
    frag_uv = uv;
    frag_normal = (model * vec4(normal, 0.0)).xyz;
    frag_world = world.xyz;
    frag_local = position * vec3(length(model_x.xyz), length(model_y.xyz),
                                 length(model_z.xyz));
    frag_surface = instance_surface > 0.5 ? instance_surface : vertex_surface;
    if (frag_surface > 12.5) { // blades of grass
        float bend = frag_local.y * frag_local.y * 0.28;
        float phase = wind.x * 1.7 + world.x * 0.7 + world.z * 0.5;
        world.x += bend * (sin(phase) + 0.4 * sin(phase * 2.7 + world.z));
        world.z += bend * 0.5 * sin(phase * 0.8 + 1.0);
        frag_world = world.xyz;
    }
    gl_Position = viewproj * world;
}

@end
////////////////////////////////////////////////////////////////////////////////
@fs pbr_fs

uniform texture2D model_image;
uniform sampler model_sampler;
@image_sample_type shadow_map depth
uniform texture2D shadow_map;
@sampler_type shadow_sampler comparison
uniform sampler shadow_sampler;
// A random value for each texel
uniform texture2D noise_map;
uniform sampler noise_sampler;

uniform pbr_fs_params {
    // From the world to the shadow map
    mat4 shadow_matrix;
    vec4 light_color;
    vec4 ambient_color;
    vec4 sky_color;
    vec3 light_dir;
    float lightness;
    vec3 eye;
    float seconds;
    float shadow_strength;
    float shadow_texel;
    // How far to move out of a surface, so that it doesn't shade itself
    float shadow_offset;
    float detail;
};

in vec4 color;
in vec2 frag_uv;
in vec3 frag_normal;
in vec3 frag_world;
in vec3 frag_local;
in float frag_surface;
out vec4 frag_color;

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

float noise(vec2 p) {
    vec2 cell = floor(p);
    vec2 f = p - cell;
    f = f * f * (3.0 - 2.0 * f);
    // The sampler blends the four values around it.
    return textureLod(sampler2D(noise_map, noise_sampler),
                      (cell + f + 0.5) / 256.0, 0.0).r;
}

float clouds(vec2 p) {
    return noise(p) * 0.55 + noise(p * 2.1 + 17.0) * 0.3 +
           noise(p * 4.3 + 41.0) * 0.15;
}

// 1 up close and 0 where a pattern of this size would only flicker
float visible(vec2 p, float size) {
    vec2 w = fwidth(p);
    return 1.0 - smoothstep(0.2, 0.7, max(w.x, w.y) / size);
}

// Lays a pattern flat on whichever side of a box this is.
vec2 flat_position(vec3 p, vec3 n) {
    vec3 a = abs(n);
    if (a.y > 0.85) {
        return p.xz;
    }
    return a.x > a.z ? p.zy : p.xy;
}

// Rows of blocks with joints between them
float blocks(vec2 p, vec2 size, float joint, float contrast) {
    float row = floor(p.y / size.y);
    vec2 q = vec2(p.x / size.x + 0.5 * mod(row, 2.0), p.y / size.y);
    vec2 inside = (0.5 - abs(fract(q) - 0.5)) * size;
    float edge = smoothstep(joint * 0.4, joint, min(inside.x, inside.y));
    float tone = (hash(floor(q) + 3.0) - 0.5) * contrast;
    return mix(1.0, (1.0 + tone) * mix(0.8, 1.0, edge), visible(p, size.y));
}

float shadow_at(vec3 world, vec3 n) {
    vec3 p = (shadow_matrix * vec4(world + n * shadow_offset, 1.0)).xyz;
    vec2 from_middle = abs(p.xy - 0.5) * 2.0;
    float edge = smoothstep(0.85, 0.98, max(from_middle.x, from_middle.y));
    if (edge >= 1.0 || p.z >= 1.0) {
        return 1.0;
    }
    float lit = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 corner = vec2(float(i & 1), float(i >> 1)) - 0.5;
        lit += texture(sampler2DShadow(shadow_map, shadow_sampler),
                       vec3(p.xy + corner * shadow_texel * 2.0, p.z));
    }
    return mix(1.0, mix(lit * 0.25, 1.0, edge), shadow_strength);
}

void main() {
    vec4 base = texture(sampler2D(model_image, model_sampler), frag_uv) * color;
    vec3 albedo = base.rgb;
    vec3 n = normalize(frag_normal);
    vec3 to_eye = normalize(eye - frag_world);
    vec3 to_light = -normalize(light_dir);
    int surface = int(frag_surface + 0.5);
    float shine = 0.0;
    float sharpness = 40.0;
    float mirror = 0.0;

    vec2 p = flat_position(frag_world, n);
    vec2 l = flat_position(frag_local, n);
    if (detail < 0.5) {
        surface = 0;
    }
    if (surface == 1) { // grass
        vec2 g = frag_world.xz;
        float patches = clouds(g * 0.16);
        float tufts = noise(g * 2.3);
        float blades = noise(g * vec2(15.0, 7.0)) * 0.6 + noise(g * 23.0) * 0.4;
        blades = mix(0.5, blades, visible(g, 0.12));
        tufts = mix(0.5, tufts, visible(g, 0.7));
        albedo = mix(vec3(0.20, 0.42, 0.13), vec3(0.42, 0.58, 0.19),
                     clamp(patches * 0.9 + (tufts - 0.5) * 0.4, 0.0, 1.0));
        albedo *= 0.78 + 0.44 * blades;
    } else if (surface == 2) { // asphalt
        float grain = mix(0.5, noise(p * 26.0), visible(p, 0.07));
        float worn = clouds(p * 0.45);
        albedo *= (0.95 + 0.45 * worn) * (0.85 + 0.3 * grain);
    } else if (surface == 3 && n.y > 0.7) { // water
        vec2 w = frag_world.xz * 2.2;
        float t = seconds;
        float a = noise(w + vec2(t * 0.7, t * 0.35));
        float b = noise(w * 1.9 - vec2(t * 0.5, t * 0.8));
        vec2 slope = vec2(a - 0.5, b - 0.5);
        n = normalize(n + vec3(slope.x, 0.0, slope.y) * 0.5);
        albedo *= 0.75 + 0.35 * (a + b) * 0.7;
        albedo += 0.22 * smoothstep(0.62, 0.8, a * 0.5 + b * 0.5);
        shine = 0.7;
        sharpness = 70.0;
        mirror = 0.35;
    } else if (surface == 4) { // plaster
        float stains = clouds(p * 0.9);
        float grain = mix(0.5, noise(p * 22.0), visible(p, 0.08));
        albedo *= 0.9 + 0.14 * stains + 0.06 * grain;
    } else if (surface == 5) { // masonry
        albedo *= blocks(p, vec2(0.95, 0.4), 0.035, 0.16) *
                  (0.93 + 0.14 * clouds(p * 2.0));
    } else if (surface == 6) { // brick
        albedo *= blocks(p, vec2(0.42, 0.17), 0.025, 0.28);
    } else if (surface == 7) { // roof tiles
        vec2 q = abs(n.x) > abs(n.z) ? frag_world.zy : frag_world.xy;
        float column = q.x / 0.34;
        float round_tile = 0.5 - abs(fract(column) - 0.5);
        float tone = hash(vec2(floor(column), floor(q.y / 0.24))) - 0.5;
        float tile = (0.82 + 0.18 * smoothstep(0.0, 0.22, round_tile)) *
                     (1.0 + 0.1 * tone);
        albedo *= mix(1.0, tile, visible(q, 0.34)) *
                  (0.92 + 0.16 * clouds(q * 0.8));
    } else if (surface == 8) { // wood
        float grain = noise(vec2(l.x * 1.6, l.y * 24.0)) * 0.6 +
                      noise(vec2(l.x * 4.0, l.y * 60.0)) * 0.4;
        albedo *= mix(1.0, 0.8 + 0.38 * grain, visible(l, 0.06));
    } else if (surface == 9) { // leaves
        float leaf = noise(l * 7.0 + n.xz * 3.0) * 0.6 + noise(l * 17.0) * 0.4;
        albedo *= mix(1.0, 0.74 + 0.5 * leaf, visible(l, 0.13));
    } else if (surface == 10) { // metal
        shine = 0.45;
        sharpness = 28.0;
        mirror = 0.1;
    } else if (surface == 11 || surface == 3) { // glass
        float streak = p.x * 0.8 + p.y;
        albedo *= 0.92 + 0.16 * smoothstep(0.35, 0.65, noise(vec2(streak, 3.0)));
        shine = 0.6;
        sharpness = 60.0;
        mirror = 0.22;
    } else if (surface == 12) { // rock
        albedo *= 0.88 + 0.2 * clouds(l * 3.0) +
                  0.06 * mix(0.5, noise(l * 24.0), visible(l, 0.08));
    } else if (surface == 13) { // blades of grass
        // Lit like the ground they stand on, and dark down between them
        n = normalize(n * 0.35 + vec3(0.0, 1.0, 0.0));
        albedo *= mix(0.45, 1.05, smoothstep(0.0, 0.5, frag_local.y));
    }

    float facing = max(0.0, dot(to_light, n));
    float lit = facing;
    if (facing > 0.0 && shadow_strength > 0.0 && lightness < 0.99) {
        lit *= shadow_at(frag_world, normalize(frag_normal));
    }

    // More light comes from the sky than from the ground, and little of it gets
    // to where things stand on the ground.
    float sky = 0.84 + 0.16 * n.y;
    if (detail > 0.5) {
        float wall = 1.0 - smoothstep(0.4, 0.8, abs(n.y));
        sky *= 1.0 - 0.28 * wall * (1.0 - smoothstep(0.0, 0.8, frag_world.y));
    }
    vec3 light = light_color.rgb * lit + ambient_color.rgb * sky;
    vec3 shaded = albedo * light;

    vec3 halfway = normalize(to_light + to_eye);
    float glint = pow(max(0.0, dot(n, halfway)), sharpness) * shine;
    shaded += light_color.rgb * glint * step(0.001, lit) * lit;
    float grazing = pow(1.0 - max(0.0, dot(n, to_eye)), 3.0);
    shaded = mix(shaded, sky_color.rgb, mirror * (0.35 + 0.65 * grazing));

    // Bright colors come close to white slowly, so they keep their shape.
    vec3 over = max(shaded - 0.75, 0.0);
    shaded = min(shaded, 0.75) + 0.25 * (1.0 - exp(-over / 0.25));

    vec3 result = mix(shaded, base.rgb, lightness);
    float fog = smoothstep(70.0, 190.0, distance(eye, frag_world));
    result = mix(result, sky_color.rgb, fog * (1.0 - lightness) * detail);

    frag_color = vec4(result, base.a * mix(2.0, 1.0, lightness));
}
@end
////////////////////////////////////////////////////////////////////////////////
@program pbr_prog pbr_vs pbr_fs

////////////////////////////////////////////////////////////////////////////////
// Only the depth, seen from the sun
@vs shadow_vs
uniform shadow_vs_params {
    mat4 light_viewproj;
};
in vec3 position;
in vec4 model_x;
in vec4 model_y;
in vec4 model_z;
in vec4 model_w;

void main() {
    gl_Position = light_viewproj * mat4(model_x, model_y, model_z, model_w) *
                  vec4(position, 1.0);
}
@end
@fs shadow_fs
void main() {}
@end
@program shadow_prog shadow_vs shadow_fs

////////////////////////////////////////////////////////////////////////////////
// Puts the finished picture on the screen
@vs copy_vs
uniform copy_vs_params {
    vec4 flip; // y is -1 where pictures start at the top
};
out vec2 frag_uv;

void main() {
    // A triangle that is larger than the screen
    vec2 at = vec2(gl_VertexIndex == 1 ? 3.0 : -1.0,
                   gl_VertexIndex == 2 ? 3.0 : -1.0);
    frag_uv = vec2(at.x, at.y * flip.y) * 0.5 + 0.5;
    gl_Position = vec4(at, 0.5, 1.0);
}
@end
@fs copy_fs
uniform texture2D picture;
uniform sampler picture_sampler;
in vec2 frag_uv;
out vec4 frag_color;

void main() {
    frag_color = vec4(texture(sampler2D(picture, picture_sampler), frag_uv).rgb,
                      1.0);
}
@end
@program copy_prog copy_vs copy_fs
