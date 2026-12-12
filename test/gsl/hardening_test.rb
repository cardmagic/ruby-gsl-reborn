require 'test_helper'

# Indexes that count how many times to_int runs. A correct binding converts
# the object once, bounds-checks that value, and uses it for the lookup.
class CountingIndex
  def initialize(value)
    @value = value
    @calls = 0
  end

  attr_reader :calls

  def to_int
    @calls += 1
    @value
  end
end

class GSLHardeningTest < GSL::TestCase
  def test_vector_rejects_negative_and_huge_lengths
    assert_raises(RangeError) { GSL::Vector.alloc(-1) }
    assert_raises(RangeError) { GSL::Vector.calloc(-3) }
    assert_raises(RangeError) { GSL::Vector.alloc(2**40) }
    assert_raises(RangeError) { GSL::Vector::Int.alloc(-1) }
  end

  def test_vector_index_converts_once_and_bounds_checks
    v = GSL::Vector[10.0, 20.0, 30.0]
    idx = CountingIndex.new(1)
    assert_in_delta 20.0, v[idx], 1e-12
    assert_equal 1, idx.calls

    wrapped = CountingIndex.new(-1)
    assert_in_delta 30.0, v[wrapped], 1e-12
    assert_equal 1, wrapped.calls

    gathered = CountingIndex.new(2)
    assert_in_delta 30.0, v[[gathered]][0], 1e-12
    assert_equal 1, gathered.calls

    missing = CountingIndex.new(9)
    assert_raises(RangeError) { v[missing] }
    assert_equal 1, missing.calls

    v[idx] = 7.0
    assert_equal 2, idx.calls
    assert_in_delta 7.0, v[1], 1e-12

    assert_raises(RangeError) { v.stride = -1 }
    assert_raises(RangeError) { v.stride = 0 }
    v.stride = 1
    assert_equal 1, v.stride
  end

  def test_vector_int_index_converts_once
    v = GSL::Vector::Int[4, 5, 6]
    idx = CountingIndex.new(0)
    assert_equal 4, v[idx]
    assert_equal 1, idx.calls
    assert_raises(RangeError) { v[CountingIndex.new(3)] }
  end

  def test_vector_sum_checks_interrupts_without_changing_the_result
    v = GSL::Vector.alloc(2048)
    v.set_all(1.5)
    assert_in_delta 2048 * 1.5, v.sum, 1e-6
  end

  def test_vector_to_m_rejects_a_shape_smaller_than_the_vector
    v = GSL::Vector.indgen(6)
    assert_raises(RangeError) { v.to_m(-1, 3) }
    assert_raises(RangeError) { v.to_m(2, 2) }
    m = v.to_m(2, 3)
    assert_equal [2, 3], [m.size1, m.size2]
    assert_in_delta 0.0, m[0, 0], 1e-12
    assert_in_delta 5.0, m[1, 2], 1e-12
  end

  def test_matrix_rejects_negative_dimensions_and_bad_indexes
    assert_raises(RangeError) { GSL::Matrix.alloc(-1, 3) }
    assert_raises(RangeError) { GSL::Matrix.alloc(3, -2) }
    assert_raises(RangeError) { GSL::Matrix.calloc(-4, 4) }
    assert_raises(RangeError) { GSL::Matrix.eye(-1) }
    assert_raises(RangeError) { GSL::Matrix.ones(-2, 2) }
    assert_raises(RangeError) { GSL::Matrix.zeros(2, -2) }
    assert_raises(RangeError) { GSL::Matrix.identity(-3) }

    m = GSL::Matrix[[1.0, 2.0], [3.0, 4.0]]
    row = CountingIndex.new(1)
    col = CountingIndex.new(0)
    assert_in_delta 3.0, m[row, col], 1e-12
    assert_equal 1, row.calls
    assert_equal 1, col.calls

    pair = CountingIndex.new(-1)
    assert_in_delta 4.0, m[[pair, 1]], 1e-12
    assert_equal 1, pair.calls

    assert_raises(RangeError) { m[2, 0] }
    assert_raises(RangeError) { m[0, -3] }
    assert_raises(RangeError) { m.row(4) }
    assert_raises(RangeError) { m.column(-3) }

    view = m.row(-1)
    assert_in_delta 3.0, view[0], 1e-12
    assert_in_delta 4.0, view[1], 1e-12
  end

  def test_matrix_column_median_reads_only_the_column
    m = GSL::Matrix[[1.0, 10.0], [3.0, 30.0], [2.0, 20.0]]
    assert_in_delta 2.0, m.column(0).median, 1e-12
    assert_in_delta 20.0, m.column(1).median, 1e-12
    # Two samples: GSL reports the average of the two central values.
    assert_in_delta 16.5, m.row(1).median, 1e-12
  end

  def test_block_index_is_bounds_checked
    b = GSL::Block.alloc(4)
    b[0] = 1.5
    b[3] = 2.5
    assert_in_delta 2.5, b[-1], 1e-12
    idx = CountingIndex.new(0)
    assert_in_delta 1.5, b[idx], 1e-12
    assert_equal 1, idx.calls
    assert_in_delta 1.5, b[[idx]][0], 1e-12
    assert_equal 2, idx.calls
    assert_raises(RangeError) { b[4] }
    assert_raises(RangeError) { b[-5] }
    assert_raises(RangeError) { b[4] = 1.0 }
    assert_raises(RangeError) { GSL::Block.alloc(-2) }
  end

  def test_permutation_index_is_bounds_checked
    p = GSL::Permutation.alloc(4)
    assert_equal 0, p[0]
    assert_equal 3, p[-1]
    idx = CountingIndex.new(2)
    assert_equal 2, p[idx]
    assert_equal 1, idx.calls
    assert_raises(RangeError) { p[4] }
    assert_raises(RangeError) { p[-5] }
    assert_raises(RangeError) { p[4] = 1 }
    assert_raises(RangeError) { p[0] = -1 }
    assert_raises(RangeError) { GSL::Permutation.alloc(-1) }
  end

  def test_histogram_sizes_ranges_and_bin_spans
    assert_raises(RangeError) { GSL::Histogram.alloc(-5) }
    assert_raises(RangeError) { GSL::Histogram.alloc([]) }
    assert_raises(RangeError) { GSL::Histogram.calloc(-1) }

    h = GSL::Histogram.calloc_range(GSL::Vector[0.0, 1.0, 2.0, 4.0])
    assert_equal 3, h.bins
    assert_in_delta 0.0, h.min, 1e-12
    assert_in_delta 4.0, h.max, 1e-12

    short = GSL::Vector[0.0, 1.0]
    assert_raises(RangeError) { GSL::Histogram.calloc_range(2, short) }

    hist = GSL::Histogram.alloc(4, 0.0, 4.0)
    hist.increment(0.5)
    hist.increment(1.5)
    assert_in_delta 1.0, hist[1], 1e-12
    assert_in_delta 1.0, hist[-3], 1e-12
    assert_raises(RangeError) { hist[4] }
    assert_raises(RangeError) { hist[-9] }
    assert_raises(RangeError) { hist.sum(3, 1) }
    assert_raises(RangeError) { hist.sum(-10, 1) }
    assert_raises(RangeError) { hist.fit_exponential(3, 0) }

    edges = GSL::Vector[0.0, 1.0, 2.0, 3.0, 4.0]
    hist.set_ranges(edges)
    assert_raises(RangeError) { hist.set_ranges(edges, 8) }
  end

  def test_histogram3d_dimensions_and_indexes
    assert_raises(RangeError) { GSL::Histogram3d.alloc(-1, 2, 2) }
    assert_raises(RangeError) { GSL::Histogram3d.alloc([], [], []) }

    h = GSL::Histogram3d.alloc(2, 2, 2)
    assert_raises(RangeError) { h[5] }
    assert_raises(RangeError) { h[0, 5] }
    assert_raises(RangeError) { h[-3, 0, 0] }
    idx = CountingIndex.new(1)
    assert_kind_of Float, h[[idx, 0, 0]]
    assert_equal 1, idx.calls
    assert_raises(RangeError) { h.xyproject(-5, 0) }
  end

  def test_fft_and_poly_workspace_reject_negative_lengths
    assert_raises(RangeError) { GSL::FFT::ComplexWavetable.alloc(-1) }
    assert_raises(RangeError) { GSL::FFT::RealWavetable.alloc(-2) }
    assert_raises(RangeError) { GSL::FFT::HalfComplexWavetable.alloc(-3) }
    assert_raises(RangeError) { GSL::FFT::ComplexWorkspace.alloc(-1) }
    assert_raises(RangeError) { GSL::FFT::RealWorkspace.alloc(-4) }
    assert_raises(RangeError) { GSL::Poly::Complex::Workspace.alloc(-4) }

    table = GSL::FFT::ComplexWavetable.alloc(8)
    assert_kind_of GSL::FFT::ComplexWavetable, table
  end
end
