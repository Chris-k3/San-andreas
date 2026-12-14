// Filtro de color de PS2: la imagen por el primer color del ciclo del dia al doble, mas la imagen corrida medio
// pixel (el desenfoque de PS2) por el segundo color al doble y su alfa. Escrito para reSA Android Evolved.
// u_param: x, y = desenfoque en pixeles de 640 de ancho; z = fuerza del color 1; w = fuerza del color 2.
void main()
{
    vec3 c = texture2D(u_escena, v_uv).rgb;
    vec2 corrido = vec2(u_param.x, -u_param.y) * (u_resolucion.x / 640.0) * u_texel;
    vec3 b = texture2D(u_escena, v_uv + corrido).rgb;
    vec3 c1 = mix(vec3(0.5), u_color1.rgb, u_param.z);
    vec3 r = min(c * c1 * 2.0, 1.0);
    r += min(b * u_color2.rgb * 2.0, 1.0) * u_color2.a * u_param.w;
    gl_FragColor = vec4(min(r, 1.0), 1.0);
}
