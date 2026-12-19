require 'test_helper'

# GSL 2.6 added gsl_vector_axpby, the BLAS-style update
# y <- alpha * x + beta * y for double vectors. The binding is
# registered only when the linked GSL is 2.6 or newer, so this
# file is omitted on older GSL.
class VectorAxpbyTest < GSL::TestCase
  def setup
    omit 'vector axpby requires GSL 2.6' unless gsl_version_at_least?(2, 6)
  end

  def test_axpby_updates_in_place_and_returns_self
    y = GSL::Vector[1.0, -2.0, 3.5]
    x = GSL::Vector[2.0, 0.5, -1.0]
    assert_same y, y.axpby(2.0, x, -0.5)
    # y[i] == 2.0 * x[i] + (-0.5) * y[i]
    assert_in_delta 3.5,   y[0], 1e-12
    assert_in_delta 2.0,   y[1], 1e-12
    assert_in_delta(-3.75, y[2], 1e-12)
    # x is left unchanged
    assert_in_delta 2.0,  x[0], 1e-12
    assert_in_delta 0.5,  x[1], 1e-12
    assert_in_delta(-1.0, x[2], 1e-12)
  end

  def test_beta_zero_ignores_previous_y
    y = GSL::Vector[Float::NAN, 2.0]
    x = GSL::Vector[1.5, 2.0]
    assert_same y, y.axpby(3.0, x, 0.0)
    # GSL assigns alpha * x directly when beta is zero, so the
    # NaN in y[0] does not leak into the result.
    assert_in_delta 4.5, y[0], 1e-12
    assert_in_delta 6.0, y[1], 1e-12
  end

  def test_alpha_zero_keeps_beta_times_y
    y = GSL::Vector[4.0, -2.0]
    x = GSL::Vector[100.0, 100.0]
    assert_same y, y.axpby(0.0, x, 2.5)
    assert_in_delta 10.0, y[0], 1e-12
    assert_in_delta(-5.0, y[1], 1e-12)
  end

  def test_offset_and_strided_views
    full_y = GSL::Vector[0.0, 1.0, 2.0, 3.0, 4.0]
    full_x = GSL::Vector[10.0, 20.0, 30.0, 40.0, 50.0]
    y = full_y.subvector(1, 3)                # offset view [1, 2, 3]
    x = full_x.subvector_with_stride(0, 2, 3) # strided view [10, 30, 50]
    assert_same y, y.axpby(2.0, x, 1.0)
    assert_in_delta 21.0,  full_y[1], 1e-12 # 2 * 10 + 1
    assert_in_delta 62.0,  full_y[2], 1e-12 # 2 * 30 + 2
    assert_in_delta 103.0, full_y[3], 1e-12 # 2 * 50 + 3
    # elements outside the views are untouched
    assert_in_delta 0.0, full_y[0], 1e-12
    assert_in_delta 4.0, full_y[4], 1e-12
  end

  def test_length_mismatch_raises_argument_error
    y = GSL::Vector[1.0, 2.0]
    assert_raise(ArgumentError) { y.axpby(1.0, GSL::Vector[1.0], 1.0) }
    assert_raise(ArgumentError) { y.axpby(1.0, GSL::Vector[1.0, 2.0, 3.0], 1.0) }
  end

  def test_non_vector_x_raises_type_error
    y = GSL::Vector[1.0, 2.0]
    assert_raise(TypeError) { y.axpby(1.0, [1.0, 2.0], 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, nil, 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, GSL::Vector::Int[1, 2], 1.0) }
  end

  def test_non_numeric_scalars_raise_type_error
    y = GSL::Vector[1.0, 2.0]
    x = GSL::Vector[1.0, 1.0]
    assert_raise(TypeError) { y.axpby(nil, x, 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, x, nil) }
    assert_raise(TypeError) { y.axpby([], x, 1.0) }
  end

  def test_wrong_number_of_arguments
    y = GSL::Vector[1.0, 2.0]
    x = GSL::Vector[1.0, 2.0]
    assert_raise(ArgumentError) { y.axpby(1.0, x) }
    assert_raise(ArgumentError) { y.axpby(1.0, x, 1.0, 1.0) }
  end
end