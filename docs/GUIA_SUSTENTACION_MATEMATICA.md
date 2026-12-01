# Guía Rápida para Sustentación y Cálculos Manuales (3 puntos)

## 1. Pipeline Gráfico Completo (del vértice local a píxel en pantalla)
1. **Coordenadas de Mundo:**
   $$p_{\text{mundo}} = M \cdot p_{\text{local}}, \quad M = T \cdot R_x \cdot R_y \cdot R_z \cdot S$$
2. **Coordenadas de Vista (Cámara):**
   $$p_{\text{vista}} = V \cdot p_{\text{mundo}}$$
3. **Coordenadas de Recorte (Clip Space):**
   $$p_{\text{clip}} = P \cdot p_{\text{vista}} = (x_c, y_c, z_c, w_c)^T$$
   * **Criterio de Clipping:** Un vértice está dentro del frustum si y solo si:
     $$w_c > 0,\quad -w_c \le x_c, y_c, z_c \le w_c$$
4. **División Perspectiva (NDC):**
   $$p_{\text{ndc}} = \left(\frac{x_c}{w_c}, \frac{y_c}{w_c}, \frac{z_c}{w_c}\right) \in [-1, 1]^3$$
5. **Transformación de Viewport (Ventana $W \times H$):**
   $$x_w = \frac{x_{\text{ndc}} + 1}{2} \cdot W, \quad y_w = \frac{1 - y_{\text{ndc}}}{2} \cdot H, \quad z_w = \frac{z_{\text{ndc}} + 1}{2}$$

## 2. Proceso Inverso: Ray Casting desde Clic de Mouse $(x_w, y_w)$
1. Convertir píxel a NDC: $x = \frac{2x_w}{W} - 1$, $y = 1 - \frac{2y_w}{H}$.
2. Desproyectar plano cercano ($z=-1$) y lejano ($z=+1$) usando $(P \cdot V)^{-1}$:
   $$p_{\text{near}} = \text{divW}\big((P V)^{-1} (x, y, -1, 1)^T\big), \quad p_{\text{far}} = \text{divW}\big((P V)^{-1} (x, y, 1, 1)^T\big)$$
3. Dirección del rayo: $\vec{d} = \text{normalize}(p_{\text{far}} - p_{\text{near}})$.
4. Intersección exacta Rayo–Triángulo con **Möller–Trumbore** en `PipelineInspector.cpp`.
