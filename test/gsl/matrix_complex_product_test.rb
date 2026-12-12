require 'test_helper'

class MatrixComplexProductTest < GSL::TestCase
  def assert_z(z, re, im, tol = 1e-10)
    assert_in_delta re, z.real, tol
    assert_in_delta im, z.imag, tol
  end

  def complex_matrix(rows)
    m = GSL::Matrix::Complex.alloc(rows.length, rows[0].length)
    rows.each_with_index do |row, i|
      row.each_with_index do |(re, im), j|
        m[i, j] = GSL::Complex.alloc(re, im)
      end
    end
    m
  end

  def test_square_product
    left = complex_matrix([[[1, 1], [2, 0]], [[0, 0], [3, -1]]])
    right = complex_matrix([[[1, 0], [0, 1]], [[2, 0], [1, 0]]])
    result = left * right

    assert_instance_of GSL::Matrix::Complex, result
    assert_equal 2, result.size1
    assert_equal 2, result.size2
    assert_z result[0, 0], 5, 1
    assert_z result[0, 1], 1, 1
    assert_z result[1, 0], 6, -2
    assert_z result[1, 1], 3, -1
  end

  def test_nonsquare_row_times_square
    left = complex_matrix([[[1, 1], [2, 0], [3, 0]]])
    right = GSL::Matrix::Complex.alloc(3, 3)
    right.set_identity
    result = left * right

    assert_equal 1, result.size1
    assert_equal 3, result.size2
    assert_z result[0, 0], 1, 1
    assert_z result[0, 1], 2, 0
    assert_z result[0, 2], 3, 0
  end

  def test_nonsquare_product_changes_column_count
    left = complex_matrix([[[1, 1], [2, 0], [0, 1]]])
    right = complex_matrix([[[1, 0], [0, 0]], [[0, 0], [1, 0]], [[1, 0], [1, 0]]])
    result = left * right

    assert_equal 1, result.size1
    assert_equal 2, result.size2
    assert_z result[0, 0], 1, 2
    assert_z result[0, 1], 2, 1
  end

  def test_wide_times_tall
    left = complex_matrix([
      [[1, 0], [0, 1], [2, 0]],
      [[0, 0], [1, 0], [0, 0]]
    ])
    right = complex_matrix([[[1, 0], [3, 0]], [[0, 1], [1, 0]], [[0, 0], [0, 1]]])
    result = left * right

    assert_equal 2, result.size1
    assert_equal 2, result.size2
    # (0+1i)*(0+1i) = -1, so the (0, 0) entry is 1 + -1 + 0.
    assert_z result[0, 0], 0, 0
    assert_z result[0, 1], 3, 3
    assert_z result[1, 0], 0, 1
    assert_z result[1, 1], 1, 0
  end

  def test_product_with_real_matrix
    left = complex_matrix([[[1, 2], [3, 0], [0, 1]]])
    right = GSL::Matrix.alloc([1.0, 0.0], [0.0, 1.0], [1.0, 1.0])
    result = left * right

    assert_instance_of GSL::Matrix::Complex, result
    assert_equal [1, 2], result.shape
    assert_z result[0, 0], 1, 3
    assert_z result[0, 1], 3, 1
  end

  def test_real_matrix_times_complex_matrix
    left = GSL::Matrix.alloc([1.0, 0.0, 2.0], [0.0, 1.0, 0.0])
    right = complex_matrix([[[1, 0], [4, 0]], [[0, 1], [1, 0]], [[0, 0], [0, 1]]])
    result = left * right

    assert_instance_of GSL::Matrix::Complex, result
    assert_equal [2, 2], result.shape
    assert_z result[0, 0], 1, 0
    assert_z result[0, 1], 4, 2
    assert_z result[1, 0], 0, 1
    assert_z result[1, 1], 1, 0
  end

  def test_inner_dimension_mismatch
    left = GSL::Matrix::Complex.alloc(1, 3)
    right = GSL::Matrix::Complex.alloc(2, 2)
    error = assert_raises(IndexError) { left * right }
    assert_match(/dimensions/, error.message)
    error = assert_raises(IndexError) { left.mul(right) }
    assert_match(/dimensions/, error.message)
  end

  def test_real_times_complex_dimension_mismatch
    left = GSL::Matrix.alloc(2, 3)
    right = GSL::Matrix::Complex.alloc(2, 2)
    error = assert_raises(IndexError) { left * right }
    assert_match(/dimensions/, error.message)
  end

  def test_mul_bang_keeps_receiver_when_shape_matches
    receiver = complex_matrix([
      [[1, 0], [2, 0], [3, 0]],
      [[0, 1], [0, 0], [1, 0]]
    ])
    right = GSL::Matrix::Complex.alloc(3, 3)
    right.set_identity
    result = receiver.mul!(right)

    assert_equal receiver.object_id, result.object_id
    assert_equal [2, 3], receiver.shape
    assert_z receiver[0, 0], 1, 0
    assert_z receiver[0, 2], 3, 0
    assert_z receiver[1, 0], 0, 1
  end

  def test_mul_bang_rejects_shape_change
    receiver = GSL::Matrix::Complex.alloc(2, 3)
    right = GSL::Matrix::Complex.alloc(3, 1)
    assert_raises(IndexError) { receiver.mul!(right) }
  end

  def test_scalar_and_elementwise_are_not_matrix_products
    m = complex_matrix([[[2, 3], [4, 0]], [[0, 1], [1, -1]]])

    scaled = m * 2
    assert_equal [2, 2], scaled.shape
    assert_z scaled[0, 0], 4, 6
    assert_z scaled[1, 1], 2, -2

    scaled = m * 0.5
    assert_z scaled[0, 0], 1, 1.5

    factor = GSL::Complex.alloc(0, 1)
    scaled = m * factor
    assert_z scaled[0, 0], -3, 2

    other = complex_matrix([[[2, 0], [0.5, 0]], [[1, 0], [4, 0]]])
    elementwise = m.mul_elements(other)
    assert_equal [2, 2], elementwise.shape
    assert_z elementwise[0, 0], 4, 6
    assert_z elementwise[0, 1], 2, 0
    assert_z elementwise[1, 0], 0, 1
    assert_z elementwise[1, 1], 4, -4

    # Same-shape rows cannot be multiplied; element-wise mul still applies.
    row = complex_matrix([[[2, 0], [3, 0], [4, 0]]])
    other_row = complex_matrix([[[5, 0], [6, 0], [7, 0]]])
    error = assert_raises(IndexError) { row * other_row }
    assert_match(/dimensions/, error.message)
    product = row.mul_elements(other_row)
    assert_equal [1, 3], product.shape
    assert_z product[0, 0], 10, 0
    assert_z product[0, 1], 18, 0
    assert_z product[0, 2], 28, 0
  end

  def test_nonsquare_times_vector
    m = complex_matrix([[[1, 1], [2, 0], [0, 1]]])
    v = GSL::Vector.alloc(1.0, 1.0, 1.0)
    result = m * v

    assert_instance_of GSL::Vector::Complex, result
    assert_equal 1, result.size
    assert_z result[0], 3, 2
  end

  def test_vector_length_mismatch
    m = GSL::Matrix::Complex.alloc(1, 3)
    v = GSL::Vector.alloc(1.0, 2.0)
    error = assert_raises(IndexError) { m * v }
    assert_match(/dimensions/, error.message)
  end

  def test_assign_ruby_complex
    q = GSL::Matrix::Complex.alloc(2, 2)
    q[0, 0] = Complex(2, 3)
    q[1, 1] = Complex(-4, 0.5)

    assert_z q[0, 0], 2, 3
    assert_z q[1, 1], -4, 0.5
    assert_z q[0, 1], 0, 0

    q[0, 1] = GSL::Complex.alloc(8, 9)
    assert_z q[0, 1], 8, 9

    q[1, 0] = [1.5, -2.5]
    assert_z q[1, 0], 1.5, -2.5
  end
end
