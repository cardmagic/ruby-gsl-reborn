require 'test_helper'

class MatrixNmfTest < GSL::TestCase

  def setup
    @m1 = GSL::Matrix.alloc([6, 7, 8], [2, 3, 4], [3, 4, 5])
    @m2 = GSL::Matrix.alloc([6, 7, 8], [2, 3, 4], [3, 4, 7])
  end

  def test_difcost
    assert_equal 0, GSL::Matrix::NMF.difcost(@m1, @m1)
    assert_equal 4, GSL::Matrix::NMF.difcost(@m1, @m2)
  end

  def test_nmf
    [2, 3, 4, 5].each { |cols|
      res = GSL::Matrix::NMF.nmf(@m1, cols)
      assert_equal [3, cols], res[0].size
      assert_equal [cols, 3], res[1].size

      cost = GSL::Matrix::NMF.difcost(@m1, res[0] * res[1])
      assert cost <= 0.0001, "Cols: #{cols}, Delta: #{cost}"
    }
  end

  def test_matrix_nmf
    [2, 3, 4, 5].each { |cols|
      res = @m1.nmf(cols)
      assert_equal [3, cols], res[0].size
      assert_equal [cols, 3], res[1].size

      cost = GSL::Matrix::NMF.difcost(@m1, res[0] * res[1])
      assert cost <= 0.0001, "Cols: #{cols}, Delta: #{cost}"
    }
  end

  def test_nmf_is_deterministic
    [1, 2, 3, 4, 5].each { |cols|
      w1, h1 = GSL::Matrix::NMF.nmf(@m1, cols)
      w2, h2 = GSL::Matrix::NMF.nmf(@m1, cols)
      assert_equal w1.to_a, w2.to_a, "Cols: #{cols}"
      assert_equal h1.to_a, h2.to_a, "Cols: #{cols}"
    }
  end

  def test_nmf_with_zero_row_and_column
    m = GSL::Matrix.alloc([6, 0, 8], [0, 0, 0], [3, 0, 5])
    [2, 3, 4].each { |cols|
      w, h = m.nmf(cols)
      (w.to_a + h.to_a).flatten.each { |x|
        assert x.finite?, "Cols: #{cols}, entry #{x}"
        assert x >= 0, "Cols: #{cols}, entry #{x}"
      }
      cost = GSL::Matrix::NMF.difcost(m, w * h)
      assert cost <= 0.0001, "Cols: #{cols}, Delta: #{cost}"
    }
  end

  def test_nmf_with_zero_matrix
    w, h = GSL::Matrix.calloc(2, 3).nmf(2)
    assert_equal 0, GSL::Matrix::NMF.difcost(GSL::Matrix.calloc(2, 3), w * h)
  end

  def test_nmf_rejects_bad_arguments
    assert_raises(ArgumentError) { GSL::Matrix.alloc([1, -1], [2, 3]).nmf(2) }
    assert_raises(ArgumentError) { @m1.nmf(0) }
    assert_raises(ArgumentError) { @m1.nmf(-1) }
  end

end
