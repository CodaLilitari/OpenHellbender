/* What every shader of the world knows of the view: struct OhbView in ../draw.h. */
struct View {
    mat4  clip;                                          /* from places relative to the eye, x right, y up, z ahead */
    vec4  eye;                                           /* x, y, z in 0 to 1024; w: seconds */
    vec4  right, up, ahead;                              /* the eye's own axes; w of the first two: how far the picture's edges are at 1 ahead,
                                                          * and of the last: how far above the middle that is, in half pictures */
    vec4  fog;                                           /* its colour; w: the clouds' picture */
    vec4  reach;                                         /* x: where fog begins, y: how much further it is thick; z, w: the same for the sky */
    vec4  sky;                                           /* x: the clouds' height, y, z: how far they have gone, w: an OhbSky */
    vec4  flash;                                         /* x: how much of all light the lightning gives now; y: 1 for fog by depth, as in 1996,
                                                          * and not by distance; z, w: the picture's size in pixels */
    vec4  above[16];                                     /* the sky above the clouds, from the horizon up */
    vec4  lamp, beam;                                    /* the ship's headlight: where from the eye, and how bright; which way it looks, and how far it reaches */
    vec4  glow[16];                                      /* what lights up its surroundings just now, shots and explosions: where from the eye, and how much */
};
