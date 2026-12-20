require 'test_helper'

# GSL 2.6 added gsl_vector_complex_axpby, the BLAS-style update
# y <- alpha * x + beta * y for complex vectors, and GSL 2.8 added
# gsl_vector_complex_div_real, which divides a complex vector by a
# real vector element by element. Each binding is registered only
# when the linked GSL is new enough, so the two test classes below
# omit themselves on older GSL.
class VectorComplexAxpbyTest < GSL::TestCase
  def setup
    omit 'complex vector axpby requires GSL 2.6' unless gsl_version_at_least?(2, 6)
  end

  def test_axpby_updates_in_place_and_returns_self
    y = GSL::Vector::Complex[[1.0, 2.0], [-3.0, 4.5]]
    x = GSL::Vector::Complex[[2.0, 0.5], [1.0, -1.0]]
    alpha = GSL::Complex.alloc(2.0, 1.0)
    beta = GSL::Complex.alloc(-0.5, 0.0)
    assert_same y, y.axpby(alpha, x, beta)
    # y[0] = (2+1i)*(2+0.5i) + (-0.5+0i)*(1+2i) = (3.5+3i) + (-0.5-1i)
    assert_in_delta 3.0,  y[0].real, 1e-12
    assert_in_delta 2.0,  y[0].imag, 1e-12
    # y[1] = (2+1i)*(1-1i) + (-0.5+0i)*(-3+4.5i) = (3-1i) + (1.5-2.25i)
    assert_in_delta 4.5,   y[1].real, 1e-12
    assert_in_delta(-3.25, y[1].imag, 1e-12)
    # x is read-only and must be unchanged
    assert_in_delta 2.0,  x[0].real, 1e-12
    assert_in_delta 0.5,  x[0].imag, 1e-12
    assert_in_delta 1.0,  x[1].real, 1e-12
    assert_in_delta(-1.0, x[1].imag, 1e-12)
  end

  def test_axpby_with_real_scalars
    y = GSL::Vector::Complex[[1.0, 2.0], [3.0, -4.0]]
    x = GSL::Vector::Complex[[2.0, 0.0], [-1.0, 5.0]]
    assert_same y, y.axpby(2.0, x, -0.5)
    # y[0] = 2*(2+0i)  - 0.5*(1+2i) = (4+0i)  + (-0.5-1i)
    assert_in_delta 3.5,  y[0].real, 1e-12
    assert_in_delta(-1.0, y[0].imag, 1e-12)
    # y[1] = 2*(-1+5i) - 0.5*(3-4i) = (-2+10i) + (-1.5+2i)
    assert_in_delta(-3.5, y[1].real, 1e-12)
    assert_in_delta 12.0, y[1].imag, 1e-12
  end

  def test_axpby_with_ruby_complex_scalars
    y = GSL::Vector::Complex[[1.0, 0.0], [2.0, 0.0]]
    x = GSL::Vector::Complex[[1.0, 1.0], [0.0, 1.0]]
    assert_same y, y.axpby(Complex(0.0, 1.0), x, Complex(1.0, 0.0))
    # y[0] = (0+1i)*(1+1i) + (1+0i)*(1+0i) = (-1+1i) + (1+0i)
    assert_in_delta 0.0, y[0].real, 1e-12
    assert_in_delta 1.0, y[0].imag, 1e-12
    # y[1] = (0+1i)*(0+1i) + (1+0i)*(2+0i) = (-1+0i) + (2+0i)
    assert_in_delta 1.0, y[1].real, 1e-12
    assert_in_delta 0.0, y[1].imag, 1e-12
  end

  def test_beta_zero_ignores_previous_y
    y = GSL::Vector::Complex[[Float::NAN, 0.0], [2.0, 0.0]]
    x = GSL::Vector::Complex[[1.5, 0.0], [2.0, 0.0]]
    assert_same y, y.axpby(3.0, x, 0.0)
    # GSL assigns alpha * x directly when beta is zero, so the
    # NaN in y[0] does not leak into the result.
    assert_in_delta 4.5, y[0].real, 1e-12
    assert_in_delta 0.0, y[0].imag, 1e-12
    assert_in_delta 6.0, y[1].real, 1e-12
    assert_in_delta 0.0, y[1].imag, 1e-12
  end

  def test_alpha_zero_keeps_beta_times_y
    y = GSL::Vector::Complex[[4.0, -2.0], [0.0, 1.0]]
    x = GSL::Vector::Complex[[100.0, 100.0], [-100.0, -100.0]]
    assert_same y, y.axpby(0.0, x, 2.5)
    assert_in_delta 10.0, y[0].real, 1e-12
    assert_in_delta(-5.0, y[0].imag, 1e-12)
    assert_in_delta 0.0, y[1].real, 1e-12
    assert_in_delta 2.5, y[1].imag, 1e-12
  end

  def test_offset_and_strided_views
    full_y = GSL::Vector::Complex[[0.0, 0.0], [1.0, 1.0], [2.0, 2.0],
                                  [3.0, 3.0], [4.0, 4.0]]
    full_x = GSL::Vector::Complex[[10.0, 0.0], [20.0, 0.0], [30.0, 0.0],
                                  [40.0, 0.0], [50.0, 0.0]]
    y = full_y.subvector(1, 3)                # offset view [1+1i, 2+2i, 3+3i]
    x = full_x.subvector_with_stride(0, 2, 3) # strided view [10, 30, 50]
    assert_same y, y.axpby(2.0, x, 1.0)
    assert_in_delta 21.0,  full_y[1].real, 1e-12 # 2 * 10 + 1
    assert_in_delta 62.0,  full_y[2].real, 1e-12 # 2 * 30 + 2
    assert_in_delta 103.0, full_y[3].real, 1e-12 # 2 * 50 + 3
    assert_in_delta 1.0,   full_y[1].imag, 1e-12
    assert_in_delta 2.0,   full_y[2].imag, 1e-12
    assert_in_delta 3.0,   full_y[3].imag, 1e-12
    assert_in_delta 0.0, full_y[0].real, 1e-12
    assert_in_delta 4.0, full_y[4].real, 1e-12
  end

  def test_length_mismatch_raises_argument_error
    y = GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0], [3.0, 3.0]]
    assert_raise(ArgumentError) { y.axpby(1.0, GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]], 1.0) }
    assert_raise(ArgumentError) { y.axpby(1.0, GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0], [3.0, 3.0], [4.0, 4.0]], 1.0) }
  end

  def test_non_vector_x_raises_type_error
    y = GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]]
    assert_raise(TypeError) { y.axpby(1.0, GSL::Vector[1.0, 2.0], 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, [1.0, 2.0], 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, nil, 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, GSL::Vector::Int[1, 2], 1.0) }
  end

  def test_wrong_number_of_arguments
    y = GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]]
    x = GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]]
    assert_raise(ArgumentError) { y.axpby(1.0, x) }
    assert_raise(ArgumentError) { y.axpby(1.0, x, 1.0, 1.0) }
  end
end

class VectorComplexDivRealTest < GSL::TestCase
  def setup
    omit 'complex vector div_real requires GSL 2.8' unless gsl_version_at_least?(2, 8)
  end

  def test_div_real_updates_in_place_and_returns_self
    a = GSL::Vector::Complex[[6.0, 4.0], [-9.0, 3.0]]
    b = GSL::Vector[2.0, 3.0]
    assert_same a, a.div_real(b)
    assert_in_delta 3.0,    a[0].real, 1e-12 # 6 / 2
    assert_in_delta 2.0,    a[0].imag, 1e-12 # 4 / 2
    assert_in_delta(-3.0, a[1].real, 1e-12) # -9 / 3
    assert_in_delta 1.0,    a[1].imag, 1e-12 # 3 / 3
    # b is read-only and must be unchanged
    assert_in_delta 2.0, b[0], 1e-12
    assert_in_delta 3.0, b[1], 1e-12
  end

  def test_div_real_with_views
    full_a = GSL::Vector::Complex[[1.0, 2.0], [6.0, 4.0], [9.0, 3.0]]
    full_b = GSL::Vector[1.0, 2.0, 3.0]
    a = full_a.subvector(1, 2) # offset view [6+4i, 9+3i]
    b = full_b.subvector(1, 2) # offset view [2, 3]
    assert_same a, a.div_real(b)
    assert_in_delta 3.0, full_a[1].real, 1e-12
    assert_in_delta 2.0, full_a[1].imag, 1e-12
    assert_in_delta 3.0, full_a[2].real, 1e-12
    assert_in_delta 1.0, full_a[2].imag, 1e-12
    assert_in_delta 1.0, full_a[0].real, 1e-12
    assert_in_delta 2.0, full_a[0].imag, 1e-12
  end

  def test_length_mismatch_raises_argument_error
    a = GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]]
    assert_raise(ArgumentError) { a.div_real(GSL::Vector[1.0]) }
    assert_raise(ArgumentError) { a.div_real(GSL::Vector[1.0, 2.0, 3.0]) }
  end

  def test_non_real_vector_b_raises_type_error
    a = GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]]
    assert_raise(TypeError) { a.div_real(GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]]) }
    assert_raise(TypeError) { a.div_real([1.0, 2.0]) }
    assert_raise(TypeError) { a.div_real(nil) }
    assert_raise(TypeError) { a.div_real(GSL::Vector::Int[1, 2]) }
  end

  def test_wrong_number_of_arguments
    a = GSL::Vector::Complex[[1.0, 1.0], [2.0, 2.0]]
    b = GSL::Vector[1.0, 2.0]
    assert_raise(ArgumentError) { a.div_real }
    assert_raise(ArgumentError) { a.div_real(b, b) }
  end
end
