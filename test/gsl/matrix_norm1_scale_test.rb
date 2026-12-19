require 'test_helper'

# GSL 2.7 added gsl_matrix_norm1, gsl_matrix_scale_rows and
# gsl_matrix_scale_columns for dense matrices. The bindings are
# registered only when the linked GSL is 2.7 or newer, so this file
# is omitted on older GSL.
class MatrixNorm1ScaleTest < GSL::TestCase
  def setup
    omit 'matrix norm1 and row/column scaling require GSL 2.7' unless gsl_version_at_least?(2, 7)
  end

  def test_norm1_is_max_absolute_column_sum
    m = GSL::Matrix.alloc([1.0, -2.0], [-3.0, 4.0])
    # column 0: |1| + |-3| = 4, column 1: |-2| + |4| = 6
    assert_in_delta 6.0, m.norm1, 1e-12
    # the Frobenius norm (GSL::Matrix#norm) is a different quantity
    assert_in_delta Math.sqrt(30.0), m.norm, 1e-12
  end

  def test_norm1_non_square_and_zero_matrices
    m = GSL::Matrix.alloc([1.0, 2.0, -3.0], [0.0, -1.0, 0.5])
    # column sums: |1| + |0| = 1, |2| + |-1| = 3, |-3| + |0.5| = 3.5
    assert_in_delta 3.5, m.norm1, 1e-12
    assert_in_delta 0.0, GSL::Matrix.alloc(2, 2).norm1, 1e-15
  end

  def test_scale_rows_scales_in_place_and_returns_self
    m = GSL::Matrix.alloc([1.0, 2.0], [3.0, 4.0])
    v = GSL::Vector[2.0, -0.5]
    assert_same m, m.scale_rows(v)
    assert_in_delta 2.0, m[0, 0], 1e-12
    assert_in_delta 4.0, m[0, 1], 1e-12
    assert_in_delta(-1.5, m[1, 0], 1e-12)
    assert_in_delta(-2.0, m[1, 1], 1e-12)
    # the scale vector itself is not modified
    assert_in_delta 2.0, v[0], 1e-12
    assert_in_delta(-0.5, v[1], 1e-12)
  end

  def test_scale_columns_non_square
    m = GSL::Matrix.alloc([1.0, 2.0, 3.0], [4.0, 5.0, 6.0])
    v = GSL::Vector[10.0, 0.5, -2.0]
    assert_same m, m.scale_columns(v)
    assert_in_delta 10.0, m[0, 0], 1e-12
    assert_in_delta 1.0, m[0, 1], 1e-12
    assert_in_delta(-6.0, m[0, 2], 1e-12)
    assert_in_delta 40.0, m[1, 0], 1e-12
    assert_in_delta 2.5, m[1, 1], 1e-12
    assert_in_delta(-12.0, m[1, 2], 1e-12)
  end

  def test_scale_vector_length_must_match_matrix_dimensions
    m = GSL::Matrix.alloc(2, 3)
    assert_raise(ArgumentError) { m.scale_rows(GSL::Vector[1.0]) }
    assert_raise(ArgumentError) { m.scale_columns(GSL::Vector[1.0, 2.0]) }
  end

  def test_scale_rejects_non_vector
    m = GSL::Matrix.alloc(2, 3)
    assert_raise(TypeError) { m.scale_rows([1.0, 2.0]) }
    assert_raise(TypeError) { m.scale_columns([1.0, 2.0, 3.0]) }
  end
end