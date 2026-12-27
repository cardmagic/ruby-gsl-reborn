require 'test_helper'

# GSL 2.9 added gsl_matrix_complex_axpby, the BLAS-style complex matrix
# update y <- alpha * x + beta * y. The binding is registered only when
# the linked GSL is 2.9 or newer, so this file omits itself on older GSL.
class MatrixComplexAxpbyTest < GSL::TestCase
  def setup
    omit 'matrix complex axpby requires GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  # Builds a GSL::Matrix::Complex from rows of Ruby Complex values.
  def complex_matrix(rows)
    m = GSL::Matrix::Complex.alloc(rows.length, rows.first.length)
    rows.each_with_index do |row, i|
      row.each_with_index do |z, j|
        m[i, j] = GSL::Complex[z.real, z.imag]
      end
    end
    m
  end

  def test_axpby_updates_in_place_and_returns_self
    y = complex_matrix([[1+2i, 3+0i], [4+0i, 5-1i]])
    x = complex_matrix([[2+0.5i, 1-1i], [3+0i, -2+0i]])
    alpha = GSL::Complex[2.0, 1.0]
    beta = GSL::Complex[-0.5, 0.0]
    assert_same y, y.axpby(alpha, x, beta)
    # y[0,0] = (2+1i)*(2+0.5i) + (-0.5+0i)*(1+2i) = (3.5+3i) + (-0.5-1i)
    assert_in_delta 3.0,  y[0, 0].real, 1e-12
    assert_in_delta 2.0,  y[0, 0].imag, 1e-12
    # y[0,1] = (2+1i)*(1-1i) + (-0.5+0i)*(3+0i) = (3-1i) + (-1.5+0i)
    assert_in_delta 1.5,  y[0, 1].real, 1e-12
    assert_in_delta(-1.0, y[0, 1].imag, 1e-12)
    # y[1,0] = (2+1i)*(3+0i) + (-0.5+0i)*(4+0i) = (6+3i) + (-2+0i)
    assert_in_delta 4.0,   y[1, 0].real, 1e-12
    assert_in_delta 3.0,   y[1, 0].imag, 1e-12
    # y[1,1] = (2+1i)*(-2+0i) + (-0.5+0i)*(5-1i) = (-4-2i) + (-2.5+0.5i)
    assert_in_delta(-6.5, y[1, 1].real, 1e-12)
    assert_in_delta(-1.5, y[1, 1].imag, 1e-12)
    # x is read-only and must be unchanged
    assert_in_delta 2.0,   x[0, 0].real, 1e-12
    assert_in_delta 0.5,   x[0, 0].imag, 1e-12
    assert_in_delta 1.0,   x[0, 1].real, 1e-12
    assert_in_delta(-1.0,  x[0, 1].imag, 1e-12)
    assert_in_delta 3.0,   x[1, 0].real, 1e-12
    assert_in_delta 0.0,   x[1, 0].imag, 1e-12
    assert_in_delta(-2.0,  x[1, 1].real, 1e-12)
    assert_in_delta 0.0,   x[1, 1].imag, 1e-12
  end

  def test_non_square_matrices
    y = complex_matrix([[1+0i, 2+0i, 3+0i], [4+0i, 5+0i, 6+0i]])
    x = complex_matrix([[10+0i, 20+0i, 30+0i], [40+0i, 50+0i, 60+0i]])
    assert_same y, y.axpby(1.0, x, 1.0)
    # y = 1*x + 1*y element by element
    assert_in_delta 11.0, y[0, 0].real, 1e-12
    assert_in_delta 22.0, y[0, 1].real, 1e-12
    assert_in_delta 33.0, y[0, 2].real, 1e-12
    assert_in_delta 44.0, y[1, 0].real, 1e-12
    assert_in_delta 55.0, y[1, 1].real, 1e-12
    assert_in_delta 66.0, y[1, 2].real, 1e-12
    assert_in_delta 0.0, y[0, 0].imag, 1e-12
    assert_in_delta 0.0, y[1, 2].imag, 1e-12
  end

  def test_square_matrices
    y = complex_matrix([[10+0i, 20+0i, 30+0i],
                        [40+0i, 50+0i, 60+0i],
                        [70+0i, 80+0i, 90+0i]])
    x = complex_matrix([[1+0i,  0+0i,  0+0i],
                        [0+0i,  2+0i,  0+0i],
                        [0+0i,  0+0i,  3+0i]])
    assert_same y, y.axpby(2.0, x, 1.0)
    # y = 2*x + y; the diagonal picks up 2, 4 and 6, the rest is unchanged
    assert_in_delta 12.0, y[0, 0].real, 1e-12
    assert_in_delta 20.0, y[0, 1].real, 1e-12
    assert_in_delta 30.0, y[0, 2].real, 1e-12
    assert_in_delta 40.0, y[1, 0].real, 1e-12
    assert_in_delta 54.0, y[1, 1].real, 1e-12
    assert_in_delta 60.0, y[1, 2].real, 1e-12
    assert_in_delta 70.0, y[2, 0].real, 1e-12
    assert_in_delta 80.0, y[2, 1].real, 1e-12
    assert_in_delta 96.0, y[2, 2].real, 1e-12
  end

  def test_axpby_with_numeric_scalars
    y = complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i]])
    x = complex_matrix([[5+0i, 6+0i], [7+0i, 8+0i]])
    assert_same y, y.axpby(2, x, 1.0)
    # y = 2*x + 1*y
    assert_in_delta 11.0, y[0, 0].real, 1e-12
    assert_in_delta 14.0, y[0, 1].real, 1e-12
    assert_in_delta 17.0, y[1, 0].real, 1e-12
    assert_in_delta 20.0, y[1, 1].real, 1e-12
    assert_in_delta 0.0, y[0, 0].imag, 1e-12
    assert_in_delta 0.0, y[1, 1].imag, 1e-12
  end

  def test_axpby_with_ruby_complex_scalars
    y = complex_matrix([[1+0i, 0+0i], [0+0i, 2+0i]])
    x = complex_matrix([[1+1i, 0+0i], [0+0i, 1+0i]])
    assert_same y, y.axpby(Complex(0.0, 1.0), x, Complex(1.0, 0.0))
    # y[0,0] = (0+1i)*(1+1i) + (1+0i)*(1+0i) = (-1+1i) + (1+0i)
    assert_in_delta 0.0, y[0, 0].real, 1e-12
    assert_in_delta 1.0, y[0, 0].imag, 1e-12
    # y[1,1] = (0+1i)*(1+0i) + (1+0i)*(2+0i) = (0+1i) + (2+0i)
    assert_in_delta 2.0, y[1, 1].real, 1e-12
    assert_in_delta 1.0, y[1, 1].imag, 1e-12
  end

  def test_nil_and_array_scalars
    # rb_gsl_obj_to_gsl_complex converts nil to 0+0i and an Array to
    # [real, imag], which diverges from the real-matrix axpby binding
    # where nil raises TypeError. Pin the complex-family behavior.
    y = complex_matrix([[1+1i, 2+0i], [3+0i, 4-1i]])
    x = complex_matrix([[100+0i, 100+0i], [100+0i, 100+0i]])
    assert_same y, y.axpby(nil, x, 2.5)
    # nil alpha = 0+0i, so y = 0*x + 2.5*y
    assert_in_delta 2.5,   y[0, 0].real, 1e-12
    assert_in_delta 2.5,   y[0, 0].imag, 1e-12
    assert_in_delta 5.0,   y[0, 1].real, 1e-12
    assert_in_delta 0.0,   y[0, 1].imag, 1e-12
    assert_in_delta 7.5,   y[1, 0].real, 1e-12
    assert_in_delta 0.0,   y[1, 0].imag, 1e-12
    assert_in_delta 10.0,  y[1, 1].real, 1e-12
    assert_in_delta(-2.5,  y[1, 1].imag, 1e-12)

    y = complex_matrix([[1+0i, 2+0i], [0+0i, 1+0i]])
    x = complex_matrix([[0+0i, 0+0i], [1+0i, 0+0i]])
    assert_same y, y.axpby([2.0, 1.0], x, [3.0, 0.0])
    # alpha = 2+1i, beta = 3+0i
    assert_in_delta 3.0, y[0, 0].real, 1e-12
    assert_in_delta 0.0, y[0, 0].imag, 1e-12
    assert_in_delta 6.0, y[0, 1].real, 1e-12
    assert_in_delta 0.0, y[0, 1].imag, 1e-12
    assert_in_delta 2.0, y[1, 0].real, 1e-12
    assert_in_delta 1.0, y[1, 0].imag, 1e-12
    assert_in_delta 3.0, y[1, 1].real, 1e-12
    assert_in_delta 0.0, y[1, 1].imag, 1e-12
  end

  def test_beta_zero_ignores_previous_y
    y = complex_matrix([[Complex(Float::NAN, 0.0), 2+0i], [3+0i, 4+0i]])
    x = complex_matrix([[1.5+0i, 0+0i], [0+0i, 0+0i]])
    assert_same y, y.axpby(3.0, x, 0.0)
    # GSL assigns alpha * x directly when beta is zero, so the
    # NaN in y[0,0] does not leak into the result.
    assert_in_delta 4.5, y[0, 0].real, 1e-12
    assert_in_delta 0.0, y[0, 0].imag, 1e-12
    assert_in_delta 0.0, y[0, 1].real, 1e-12
    assert_in_delta 0.0, y[1, 0].real, 1e-12
    assert_in_delta 0.0, y[1, 1].real, 1e-12
  end

  def test_alpha_zero_keeps_beta_times_y
    y = complex_matrix([[4-2i, 0+1i], [0+0i, 1+0i]])
    x = complex_matrix([[100+0i, 100+0i], [-100+0i, -100+0i]])
    assert_same y, y.axpby(0.0, x, 2.5)
    assert_in_delta 10.0, y[0, 0].real, 1e-12
    assert_in_delta(-5.0, y[0, 0].imag, 1e-12)
    assert_in_delta 0.0,  y[0, 1].real, 1e-12
    assert_in_delta 2.5,  y[0, 1].imag, 1e-12
    assert_in_delta 0.0,  y[1, 0].real, 1e-12
    assert_in_delta 2.5,  y[1, 1].real, 1e-12
  end

  def test_self_aliasing_scales_by_alpha_plus_beta
    y = complex_matrix([[1+1i, 2+0i], [0+0i, 3-1i]])
    assert_same y, y.axpby(GSL::Complex[2, 0], y, GSL::Complex[3, 0])
    # x and y are the same object, so every element becomes 2*y + 3*y = 5*y
    assert_in_delta 5.0,   y[0, 0].real, 1e-12
    assert_in_delta 5.0,   y[0, 0].imag, 1e-12
    assert_in_delta 10.0,  y[0, 1].real, 1e-12
    assert_in_delta 0.0,   y[0, 1].imag, 1e-12
    assert_in_delta 0.0,   y[1, 0].real, 1e-12
    assert_in_delta 0.0,   y[1, 0].imag, 1e-12
    assert_in_delta 15.0,  y[1, 1].real, 1e-12
    assert_in_delta(-5.0,  y[1, 1].imag, 1e-12)
  end

  def test_submatrix_views_update_the_underlying_matrix
    full_y = complex_matrix([[0+0i, 0+0i,  0+0i, 0+0i],
                             [0+0i, 1+0i,  2+0i, 0+0i],
                             [0+0i, 3+0i,  4+0i, 0+0i],
                             [0+0i, 0+0i,  0+0i, 0+0i]])
    full_x = complex_matrix([[1+0i,  2+0i,  3+0i,  4+0i],
                             [5+0i,  6+0i,  7+0i,  8+0i],
                             [9+0i,  10+0i, 11+0i, 12+0i],
                             [13+0i, 14+0i, 15+0i, 16+0i]])
    y = full_y.submatrix(1, 1, 2, 2) # [[1+0i, 2+0i], [3+0i, 4+0i]]
    x = full_x.submatrix(1, 1, 2, 2) # [[6+0i, 7+0i], [10+0i, 11+0i]]
    assert_same y, y.axpby(2.0, x, 1.0)
    # y = 2*x + y through the views: [[13, 16], [23, 26]]
    assert_in_delta 13.0, full_y[1, 1].real, 1e-12
    assert_in_delta 16.0, full_y[1, 2].real, 1e-12
    assert_in_delta 23.0, full_y[2, 1].real, 1e-12
    assert_in_delta 26.0, full_y[2, 2].real, 1e-12
    # elements outside the views are untouched
    assert_in_delta 0.0, full_y[0, 0].real, 1e-12
    assert_in_delta 0.0, full_y[1, 0].real, 1e-12
    assert_in_delta 0.0, full_y[0, 3].real, 1e-12
    assert_in_delta 0.0, full_y[3, 3].real, 1e-12
  end

  def test_dimension_mismatch_raises_argument_error
    y = complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i]])
    assert_raise(ArgumentError) { y.axpby(1.0, complex_matrix([[1+0i]]), 1.0) }
    assert_raise(ArgumentError) { y.axpby(1.0, complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i], [5+0i, 6+0i]]), 1.0) }
    assert_raise(ArgumentError) { y.axpby(1.0, complex_matrix([[1+0i, 2+0i, 3+0i], [4+0i, 5+0i, 6+0i]]), 1.0) }
  end

  def test_non_complex_matrix_x_raises_type_error
    y = complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i]])
    assert_raise(TypeError) { y.axpby(1.0, [1.0, 2.0], 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, nil, 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, GSL::Matrix[[1.0, 2.0]], 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, GSL::Vector::Complex[[1.0, 2.0]], 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, GSL::Matrix::Int.alloc(2, 2), 1.0) }
  end

  def test_non_numeric_scalars_raise_type_error
    y = complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i]])
    x = complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i]])
    assert_raise(TypeError) { y.axpby("2", x, 1.0) }
    assert_raise(TypeError) { y.axpby({}, x, 1.0) }
    assert_raise(TypeError) { y.axpby(GSL::Vector[1.0], x, 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, x, "2") }
    assert_raise(TypeError) { y.axpby(1.0, x, {}) }
    assert_raise(TypeError) { y.axpby(1.0, x, GSL::Vector[1.0]) }
  end

  def test_wrong_number_of_arguments
    y = complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i]])
    x = complex_matrix([[1+0i, 2+0i], [3+0i, 4+0i]])
    assert_raise(ArgumentError) { y.axpby(1.0, x) }
    assert_raise(ArgumentError) { y.axpby(1.0, x, 1.0, 1.0) }
  end
end
