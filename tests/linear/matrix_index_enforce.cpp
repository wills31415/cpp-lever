// The entry a[i, j] of a matrix has the narrow contract i < rows, j < columns.
#include <lever/linear.hpp>
#include <lever/rational.hpp>

int main() {
    lever::matrix<lever::rational> const a(2, 2);
    return a[2, 0] == 0 ? 0 : 1;
}
