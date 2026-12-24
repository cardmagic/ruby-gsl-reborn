require 'test_helper'

# GSL 2.9 added gsl_matrix_axpby, the BLAS-style matrix update
# y <- alpha * x + beta * y for double matrices. The binding is
# registered only when the linked GSL is 2.9 or newer, so this
# file is omitted on older GSL.
class MatrixAxpbyTest < GSL::TestCase
  def setup
    omit 'matrix axpby requires GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  def test_axpby_updates_in_place_and_returns_self
    y = GSL::Matrix.alloc([1.0, -2.0], [3.5, 0.0])
    x = GSL::Matrix.alloc([2.0, 0.5], [-1.0, 4.0])
    assert_same y, y.axpby(2.0, x, -0.5)
    # y <- 2.0 * x - 0.5 * y, elementwise
    assert_in_delta 3.5,   y[0, 0], 1e-12 # 2*2.0    - 0.5*1.0
    assert_in_delta 2.0,   y[0, 1], 1e-12 # 2*0.5    - 0.5*(-2.0)
    assert_in_delta(-3.75, y[1, 0], 1e-12) # 2*(-1.0) - 0.5*3.5
    assert_in_delta 8.0,   y[1, 1], 1e-12 # 2*4.0    - 0.5*0.0
    # x is not modified
    assert_in_delta 2.0,   x[0, 0], 1e-12
    assert_in_delta 0.5,   x[0, 1], 1e-12
    assert_in_delta(-1.0,  x[1, 0], 1e-12)
    assert_in_delta 4.0,   x[1, 1], 1e-12
  end

  def test_non_square_matrices
    y = GSL::Matrix.alloc([1.0, 2.0, 3.0], [4.0, 5.0, 6.0])       # 2x3
    x = GSL::Matrix.alloc([10.0, 20.0, 30.0], [40.0, 50.0, 60.0]) # 2x3
    assert_same y, y.axpby(0.5, x, 2.0)
    assert_in_delta 7.0,  y[0, 0], 1e-12 # 0.5*10 + 2*1
    assert_in_delta 14.0, y[0, 1], 1e-12 # 0.5*20 + 2*2
    assert_in_delta 21.0, y[0, 2], 1e-12 # 0.5*30 + 2*3
    assert_in_delta 28.0, y[1, 0], 1e-12 # 0.5*40 + 2*4
    assert_in_delta 35.0, y[1, 1], 1e-12 # 0.5*50 + 2*5
    assert_in_delta 42.0, y[1, 2], 1e-12 # 0.5*60 + 2*6
  end

  def test_integer_scalars_are_accepted
    y = GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0])
    x = GSL::Matrix.alloc([0.5, 1.0], [2.0, 4.0])
    assert_same y, y.axpby(2, x, 1)
    assert_in_delta 2.0, y[0, 0], 1e-12 # 2*0.5 + 1*1.0
    assert_in_delta 4.0, y[0, 1], 1e-12 # 2*1.0 + 1*2.0
    assert_in_delta 7.0, y[1, 0], 1e-12 # 2*2.0 + 1*3.0
    assert_in_delta 12.0, y[1, 1], 1e-12 # 2*4.0 + 1*4.0
  end

  def test_beta_zero_ignores_previous_y
    y = GSL::Matrix.alloc([Float::NAN, 2.0], [0.0, 0.0])
    x = GSL::Matrix.alloc([1.5, 2.0], [3.0, 4.0])
    assert_same y, y.axpby(3.0, x, 0.0)
    # GSL assigns alpha * x directly when beta is zero, so the
    # NaN in y[0, 0] does not leak into the result.
    assert_in_delta 4.5,  y[0, 0], 1e-12
    assert_in_delta 6.0,  y[0, 1], 1e-12
    assert_in_delta 9.0,  y[1, 0], 1e-12
    assert_in_delta 12.0, y[1, 1], 1e-12
  end

  def test_alpha_zero_keeps_beta_times_y
    y = GSL::Matrix.alloc([4.0, -2.0], [1.0, 0.5])
    x = GSL::Matrix.alloc([100.0, 100.0], [100.0, 100.0])
    assert_same y, y.axpby(0.0, x, 2.5)
    assert_in_delta 10.0,  y[0, 0], 1e-12
    assert_in_delta(-5.0,  y[0, 1], 1e-12)
    assert_in_delta 2.5,   y[1, 0], 1e-12
    assert_in_delta 1.25,  y[1, 1], 1e-12
  end

  def test_self_aliasing_scales_by_alpha_plus_beta
    y = GSL::Matrix.alloc([1.0, -2.0], [3.5, 0.0])
    assert_same y, y.axpby(2.0, y, 1.0)
    # gsl_matrix_axpby updates element by element, so x and y may be
    # the same matrix: every element becomes (alpha + beta) * y.
    assert_in_delta 3.0,   y[0, 0], 1e-12
    assert_in_delta(-6.0,  y[0, 1], 1e-12)
    assert_in_delta 10.5,  y[1, 0], 1e-12
    assert_in_delta 0.0,   y[1, 1], 1e-12
  end

  def test_submatrix_views_update_the_underlying_matrix
    full_y = GSL::Matrix.alloc([0.0, 0.0, 0.0],
                               [0.0, 1.0, 2.0],
                               [0.0, 3.0, 4.0])
    full_x = GSL::Matrix.alloc([10.0, 20.0, 30.0],
                               [40.0, 50.0, 60.0],
                               [70.0, 80.0, 90.0])
    y = full_y.submatrix(1, 1, 2, 2) # offset view [[1, 2], [3, 4]]
    x = full_x.submatrix(0, 0, 2, 2) # offset view [[10, 20], [40, 50]]
    assert_same y, y.axpby(2.0, x, 1.0)
    assert_in_delta 21.0,  full_y[1, 1], 1e-12 # 2*10 + 1
    assert_in_delta 42.0,  full_y[1, 2], 1e-12 # 2*20 + 2
    assert_in_delta 83.0,  full_y[2, 1], 1e-12 # 2*40 + 3
    assert_in_delta 104.0, full_y[2, 2], 1e-12 # 2*50 + 4
    # rows and columns outside the views keep their values
    assert_in_delta 0.0, full_y[0, 0], 1e-12
    assert_in_delta 0.0, full_y[0, 1], 1e-12
    assert_in_delta 0.0, full_y[0, 2], 1e-12
    assert_in_delta 0.0, full_y[1, 0], 1e-12
    assert_in_delta 0.0, full_y[2, 0], 1e-12
  end

  def test_dimension_mismatch_raises_argument_error
    y = GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0]) # 2x2
    assert_raise(ArgumentError) { y.axpby(1.0, GSL::Matrix.alloc([1.0]), 1.0) }
    # 3x2: size1 differs while size2 matches
    assert_raise(ArgumentError) do
      y.axpby(1.0, GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0], [5.0, 6.0]), 1.0)
    end
    # 2x3: size2 differs while size1 matches
    assert_raise(ArgumentError) do
      y.axpby(1.0, GSL::Matrix.alloc([1.0, 2.0, 3.0], [4.0, 5.0, 6.0]), 1.0)
    end
  end

  def test_non_matrix_x_raises_type_error
    y = GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0])
    assert_raise(TypeError) { y.axpby(1.0, [[1.0, 2.0], [3.0, 4.0]], 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, nil, 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, GSL::Matrix::Int.alloc([1, 2], [3, 4]), 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, GSL::Vector[1.0, 2.0], 1.0) }
  end

  def test_non_numeric_scalars_raise_type_error
    y = GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0])
    x = GSL::Matrix.alloc([1.0, 1.0], [1.0, 1.0])
    assert_raise(TypeError) { y.axpby(nil, x, 1.0) }
    assert_raise(TypeError) { y.axpby(1.0, x, nil) }
    assert_raise(TypeError) { y.axpby([], x, 1.0) }
  end

  def test_wrong_number_of_arguments
    y = GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0])
    x = GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0])
    assert_raise(ArgumentError) { y.axpby(1.0, x) }
    assert_raise(ArgumentError) { y.axpby(1.0, x, 1.0, 1.0) }
  end
end
