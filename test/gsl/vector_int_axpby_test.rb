require 'test_helper'

# GSL 2.6 added gsl_vector_int_axpby, the BLAS-style vector update
# y <- alpha * x + beta * y, bound as GSL::Vector::Int#axpby.

class GSLVectorIntAxpbyTest < GSL::TestCase
  def setup
    omit 'vector int axpby requires GSL 2.6' unless gsl_version_at_least?(2, 6)
  end

  def test_axpby_updates_in_place_and_returns_self
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20, 30]

    result = y.axpby(2, x, 3)

    assert_same y, result
    assert_equal [23, 46, 69], y.to_a
    assert_equal [10, 20, 30], x.to_a
  end

  def test_axpby_zero_alpha
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20, 30]

    assert_same y, y.axpby(0, x, 1)
    assert_equal [1, 2, 3], y.to_a
    assert_equal [10, 20, 30], x.to_a
  end

  def test_axpby_zero_beta
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20, 30]

    assert_same y, y.axpby(2, x, 0)
    assert_equal [20, 40, 60], y.to_a
    assert_equal [10, 20, 30], x.to_a
  end

  def test_axpby_negative_coefficients
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20, 30]

    assert_same y, y.axpby(-2, x, -1)
    assert_equal [-21, -42, -63], y.to_a
    assert_equal [10, 20, 30], x.to_a
  end

  def test_axpby_self_aliasing
    y = GSL::Vector::Int[1, 2, 3]

    assert_same y, y.axpby(2, y, 3)
    assert_equal [5, 10, 15], y.to_a
  end

  def test_axpby_truncates_float_scalars
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20, 30]

    assert_same y, y.axpby(2.7, x, 1.9)
    assert_equal [21, 42, 63], y.to_a
  end

  def test_axpby_mismatched_lengths_raise_argument_error
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20]

    assert_raises(ArgumentError) { y.axpby(2, x, 1) }
    assert_equal [1, 2, 3], y.to_a
  end

  def test_axpby_rejects_non_vector_int
    y = GSL::Vector::Int[1, 2, 3]

    assert_raises(TypeError) { y.axpby(2, GSL::Vector[1.0, 2.0, 3.0], 1) }
    assert_raises(TypeError) { y.axpby(2, [1, 2, 3], 1) }
    assert_equal [1, 2, 3], y.to_a
  end

  def test_axpby_rejects_non_numeric_coefficients
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20, 30]

    assert_raises(TypeError) { y.axpby("2", x, 1) }
    assert_raises(TypeError) { y.axpby(2, x, nil) }
    assert_equal [1, 2, 3], y.to_a
  end

  def test_axpby_requires_three_arguments
    y = GSL::Vector::Int[1, 2, 3]
    x = GSL::Vector::Int[10, 20, 30]

    assert_raises(ArgumentError) { y.axpby(2, x) }
    assert_equal [1, 2, 3], y.to_a
  end

  def test_subvector_views_update_the_underlying_vector
    full_y = GSL::Vector::Int[0, 0, 0, 0, 1, 2, 0, 3, 4]
    full_x = GSL::Vector::Int[1, 2, 3, 4, 0, 0, 0, 0, 0]
    y = full_y.subvector(4, 4) # view [1, 2, 0, 3]
    x = full_x.subvector(0, 4) # view [1, 2, 3, 4]

    assert_same y, y.axpby(2, x, 1)
    assert_equal [3, 6, 6, 11], y.to_a
    assert_equal [0, 0, 0, 0, 3, 6, 6, 11, 4], full_y.to_a
    assert_equal [1, 2, 3, 4, 0, 0, 0, 0, 0], full_x.to_a
  end
end