require 'test_helper'

# GSL 2.9 added gsl_matrix_int_axpby, the BLAS-style matrix update
# y <- alpha * x + beta * y for integer matrices. The binding is
# registered only when the linked GSL is 2.9 or newer, so this
# file is omitted on older GSL.
class MatrixIntAxpbyTest < GSL::TestCase
  def setup
    omit 'matrix int axpby requires GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  def test_axpby_updates_in_place_and_returns_self
    y = GSL::Matrix::Int.alloc([1, -2, 3, 0], 2, 2)
    x = GSL::Matrix::Int.alloc([2, 1, -1, 4], 2, 2)
    assert_same y, y.axpby(2, x, -1)
    # y <- 2 * x - 1 * y, elementwise
    assert_equal 3,    y[0, 0] # 2*2     - 1*1
    assert_equal 4,    y[0, 1] # 2*1     - 1*(-2)
    assert_equal(-5,   y[1, 0]) # 2*(-1) - 1*3
    assert_equal 8,    y[1, 1] # 2*4     - 1*0
    # x is not modified
    assert_equal 2,    x[0, 0]
    assert_equal 1,    x[0, 1]
    assert_equal(-1,   x[1, 0])
    assert_equal 4,    x[1, 1]
  end

  def test_non_square_matrices
    y = GSL::Matrix::Int.alloc([1, 2, 3, 4, 5, 6], 2, 3)
    x = GSL::Matrix::Int.alloc([10, 20, 30, 40, 50, 60], 2, 3)
    assert_same y, y.axpby(1, x, 2)
    assert_equal 12, y[0, 0] # 1*10 + 2*1
    assert_equal 24, y[0, 1] # 1*20 + 2*2
    assert_equal 36, y[0, 2] # 1*30 + 2*3
    assert_equal 48, y[1, 0] # 1*40 + 2*4
    assert_equal 60, y[1, 1] # 1*50 + 2*5
    assert_equal 72, y[1, 2] # 1*60 + 2*6
  end

  def test_negative_coefficients
    y = GSL::Matrix::Int.alloc([1, 1, 1, 1], 2, 2)
    x = GSL::Matrix::Int.alloc([2, 3, 4, 5], 2, 2)
    assert_same y, y.axpby(-2, x, -1)
    # y <- -2 * x - 1 * y
    assert_equal(-5,  y[0, 0]) # -2*2 - 1*1
    assert_equal(-7,  y[0, 1]) # -2*3 - 1*1
    assert_equal(-9,  y[1, 0]) # -2*4 - 1*1
    assert_equal(-11, y[1, 1]) # -2*5 - 1*1
  end

  def test_float_scalars_are_accepted_and_truncated
    y = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2)
    x = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2)
    assert_same y, y.axpby(2.0, x, 1.0)
    # NUM2INT converts the scalars with to_int, which truncates, so
    # 2.0 acts as 2 and 1.0 acts as 1.
    assert_equal 3,  y[0, 0] # 2*1 + 1*1
    assert_equal 6,  y[0, 1] # 2*2 + 1*2
    assert_equal 9,  y[1, 0] # 2*3 + 1*3
    assert_equal 12, y[1, 1] # 2*4 + 1*4

    # Fractional scalars truncate toward zero: 2.9 acts as 2 and
    # -1.5 acts as -1.
    z = GSL::Matrix::Int.alloc([0, 0, 0, 0], 2, 2)
    ones = GSL::Matrix::Int.alloc([1, 1, 1, 1], 2, 2)
    assert_same z, z.axpby(2.9, ones, 0)
    assert_equal 2, z[0, 0] # 2.9 -> 2
    assert_equal 2, z[0, 1]
    assert_same z, z.axpby(-1.5, ones, 0)
    assert_equal(-1, z[0, 0]) # -1.5 -> -1, toward zero
    assert_equal(-1, z[0, 1])
  end

  def test_beta_zero_ignores_previous_y
    y = GSL::Matrix::Int.alloc([99, 99, 99, 99], 2, 2)
    x = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2)
    assert_same y, y.axpby(3, x, 0)
    # With beta = 0 the previous values of y are irrelevant: every
    # element becomes alpha * x exactly.
    assert_equal 3,  y[0, 0]
    assert_equal 6,  y[0, 1]
    assert_equal 9,  y[1, 0]
    assert_equal 12, y[1, 1]
  end

  def test_alpha_zero_keeps_beta_times_y
    y = GSL::Matrix::Int.alloc([4, -2, 1, 3], 2, 2)
    x = GSL::Matrix::Int.alloc([100, 100, 100, 100], 2, 2)
    assert_same y, y.axpby(0, x, 2)
    assert_equal 8,   y[0, 0]
    assert_equal(-4,  y[0, 1])
    assert_equal 2,   y[1, 0]
    assert_equal 6,   y[1, 1]
  end

  def test_self_aliasing_scales_by_alpha_plus_beta
    y = GSL::Matrix::Int.alloc([1, -2, 3, 0], 2, 2)
    assert_same y, y.axpby(2, y, 3)
    # gsl_matrix_int_axpby updates element by element, so x and y may be
    # the same matrix: every element becomes (alpha + beta) * y.
    assert_equal 5,   y[0, 0]
    assert_equal(-10, y[0, 1])
    assert_equal 15,  y[1, 0]
    assert_equal 0,   y[1, 1]
  end

  def test_submatrix_views_update_the_underlying_matrix
    full_y = GSL::Matrix::Int.alloc([0, 0, 0, 0, 1, 2, 0, 3, 4], 3, 3)
    full_x = GSL::Matrix::Int.alloc([10, 20, 30, 40, 50, 60, 70, 80, 90], 3, 3)
    y = full_y.submatrix(1, 1, 2, 2) # offset view [[1, 2], [3, 4]]
    x = full_x.submatrix(0, 0, 2, 2) # offset view [[10, 20], [40, 50]]
    assert_same y, y.axpby(2, x, 1)
    assert_equal 21,  full_y[1, 1] # 2*10 + 1
    assert_equal 42,  full_y[1, 2] # 2*20 + 2
    assert_equal 83,  full_y[2, 1] # 2*40 + 3
    assert_equal 104, full_y[2, 2] # 2*50 + 4
    # rows and columns outside the views keep their values
    assert_equal 0, full_y[0, 0]
    assert_equal 0, full_y[0, 1]
    assert_equal 0, full_y[0, 2]
    assert_equal 0, full_y[1, 0]
    assert_equal 0, full_y[2, 0]
  end

  def test_dimension_mismatch_raises_argument_error
    y = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2) # 2x2
    assert_raise(ArgumentError) { y.axpby(1, GSL::Matrix::Int.alloc([1], 1, 1), 1) }
    # 3x2: size1 differs while size2 matches
    assert_raise(ArgumentError) do
      y.axpby(1, GSL::Matrix::Int.alloc([1, 2, 3, 4, 5, 6], 3, 2), 1)
    end
    # 2x3: size2 differs while size1 matches
    assert_raise(ArgumentError) do
      y.axpby(1, GSL::Matrix::Int.alloc([1, 2, 3, 4, 5, 6], 2, 3), 1)
    end
  end

  def test_non_matrix_int_x_raises_type_error
    y = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2)
    assert_raise(TypeError) { y.axpby(1, [[1, 2], [3, 4]], 1) }
    assert_raise(TypeError) { y.axpby(1, nil, 1) }
    assert_raise(TypeError) { y.axpby(1, GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0]), 1) }
    assert_raise(TypeError) { y.axpby(1, GSL::Vector::Int[1, 2], 1) }
  end

  def test_non_numeric_scalars_raise_type_error
    y = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2)
    x = GSL::Matrix::Int.alloc([1, 1, 1, 1], 2, 2)
    assert_raise(TypeError) { y.axpby(nil, x, 1) }
    assert_raise(TypeError) { y.axpby(1, x, nil) }
    assert_raise(TypeError) { y.axpby([], x, 1) }
  end

  def test_wrong_number_of_arguments
    y = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2)
    x = GSL::Matrix::Int.alloc([1, 2, 3, 4], 2, 2)
    assert_raise(ArgumentError) { y.axpby(1, x) }
    assert_raise(ArgumentError) { y.axpby(1, x, 1, 1) }
  end
end
