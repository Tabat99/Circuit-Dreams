/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Reuse elimination only when every coefficient is exactly unchanged. The
   right-hand side (charge history and source values) is solved anew each time. */
static bool le_linear_solve(cd_circuit *c, int count, double *result) {
    CdElectrical *e = c->electrical;
    if (!count) return true;
    size_t cells = (size_t)count * (size_t)count;
    if (e->factor_count != (unsigned)count) {
        void *next = malloc(2 * cells * sizeof(double) + (size_t)count * sizeof(unsigned));
        if (!next) return le_error(c, "Not enough memory for electrical factorization");
        free(e->factor);
        e->factor = next;
        e->factor_count = (unsigned)count;
        e->factor_valid = false;
    }
    double *original = e->factor, *lu = original + cells;
    unsigned *pivot = (unsigned *)(lu + cells);
    bool same = e->factor_valid;
    for (int i = 0; same && i < count; i++)
        same = !memcmp(original + (size_t)i * count, e->matrix[i], (size_t)count * sizeof(double));
    if (!same) {
        e->factor_valid = false;
        for (int i = 0; i < count; i++) {
            memcpy(original + (size_t)i * count, e->matrix[i], (size_t)count * sizeof(double));
            memcpy(lu + (size_t)i * count, e->matrix[i], (size_t)count * sizeof(double));
        }
        for (int k = 0; k < count; k++) {
            int p = k;
            for (int i = k + 1; i < count; i++)
                if (fabs(lu[(size_t)i * count + k]) > fabs(lu[(size_t)p * count + k])) p = i;
            if (fabs(lu[(size_t)p * count + k]) < 1e-24)
                return le_error(c, "Singular electrical network: check component values");
            pivot[k] = (unsigned)p;
            if (p != k)
                for (int j = k; j < count; j++) {
                    double v = lu[(size_t)k * count + j];
                    lu[(size_t)k * count + j] = lu[(size_t)p * count + j];
                    lu[(size_t)p * count + j] = v;
                }
            for (int i = k + 1; i < count; i++) {
                double f = lu[(size_t)i * count + k] / lu[(size_t)k * count + k];
                if (f != 0)
                    for (int j = k + 1; j < count; j++)
                        lu[(size_t)i * count + j] -= f * lu[(size_t)k * count + j];
                /* Keep chronological multipliers, rather than permuting older
                   columns, to replay exactly the original RHS operations. */
                lu[(size_t)i * count + k] = f;
            }
        }
        e->factor_valid = true;
    }
    for (int i = 0; i < count; i++) result[i] = e->matrix[i][e->matrix_stride - 1];
    for (int k = 0; k < count; k++) {
        unsigned p = pivot[k];
        double v = result[k]; result[k] = result[p]; result[p] = v;
        for (int i = k + 1; i < count; i++) {
            double f = lu[(size_t)i * count + k];
            if (f != 0) result[i] -= f * result[k];
        }
    }
    for (int i = count - 1; i >= 0; i--) {
        double v = result[i];
        for (int j = i + 1; j < count; j++) v -= lu[(size_t)i * count + j] * result[j];
        result[i] = v / lu[(size_t)i * count + i];
        if (!isfinite(result[i])) return le_error(c, "Electrical solver produced a non-finite voltage");
    }
    return true;
}
