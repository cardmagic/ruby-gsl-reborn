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

  def test_stride_assignment_stays_inside_the_block
    owned = GSL::Vector.indgen(6)
    assert_raises(RangeError) { owned.stride = 2 }
    assert_equal 1, owned.stride
    assert_in_delta 5.0, owned[-1], 1e-12

    one = GSL::Vector[4.0]
    one.stride = 100
    assert_equal 100, one.stride
    assert_in_delta 4.0, one[0], 1e-12
    one[0] = 9.0
    assert_in_delta 9.0, one[0], 1e-12

    base = GSL::Vector.indgen(8)
    view = base.subvector(0, 4)
    view.stride = 2
    assert_equal 2, view.stride
    assert_in_delta 0.0, view[0], 1e-12
    assert_in_delta 6.0, view[3], 1e-12
    view[3] = 60.0
    assert_in_delta 60.0, base[6], 1e-12
    assert_raises(RangeError) { view.stride = 3 }
    assert_equal 2, view.stride

    # Last element lands on the final slot of the block: (3 - 1) * 3 = 6.
    edge = GSL::Vector.indgen(8).subvector(0, 3)
    edge.stride = 3
    assert_equal 3, edge.stride
    assert_in_delta 6.0, edge[2], 1e-12
    assert_raises(RangeError) { edge.stride = 4 }
    assert_equal 3, edge.stride

    offset = GSL::Vector.indgen(8).subvector(2, 3)
    offset.stride = 2
    assert_equal [2.0, 4.0, 6.0], offset.to_a
    assert_raises(RangeError) { offset.stride = 3 }
    assert_equal 2, offset.stride

    col_base = GSL::Matrix[[1.0, 2.0, 3.0],
                           [4.0, 5.0, 6.0],
                           [7.0, 8.0, 9.0],
                           [10.0, 11.0, 12.0]]
    col = col_base.column(0)
    assert_equal 3, col.stride
    col.stride = 2
    assert_equal [1.0, 3.0, 5.0, 7.0], col.to_a
    assert_raises(RangeError) { col.stride = 4 }
    assert_equal 2, col.stride

    flat = col_base.vector_view
    assert_equal 12, flat.size
    assert_raises(RangeError) { flat.stride = 2 }
    assert_equal 1, flat.stride
    assert_in_delta 12.0, flat[-1], 1e-12

    step = CountingIndex.new(2)
    slice = GSL::Vector.indgen(9).subvector(0, 4)
    slice.stride = step
    assert_equal 1, step.calls
    assert_equal 2, slice.stride
    assert_in_delta 6.0, slice[3], 1e-12

    too_wide = CountingIndex.new(5)
    assert_raises(RangeError) { slice.stride = too_wide }
    assert_equal 1, too_wide.calls
    assert_equal 2, slice.stride

    negative = CountingIndex.new(-3)
    zero = CountingIndex.new(0)
    assert_raises(RangeError) { owned.stride = negative }
    assert_raises(RangeError) { owned.stride = zero }
    assert_equal 1, negative.calls
    assert_equal 1, zero.calls

    ints = GSL::Vector::Int[1, 2, 3, 4]
    assert_raises(RangeError) { ints.stride = 2 }
    int_base = GSL::Vector::Int[1, 2, 3, 4, 5, 6, 7, 8]
    int_view = int_base.subvector(0, 3)
    int_step = CountingIndex.new(2)
    int_view.stride = int_step
    assert_equal 1, int_step.calls
    assert_equal 2, int_view.stride
    assert_equal [1, 3, 5], int_view.to_a
    assert_raises(RangeError) { int_view.stride = 4 }
    assert_equal 2, int_view.stride
  end

  def test_subvector_arguments_convert_once
    v = GSL::Vector[1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0]
    length = CountingIndex.new(3)
    assert_equal [1.0, 2.0, 3.0], v.subvector(length).to_a
    assert_equal 1, length.calls

    tail = CountingIndex.new(-2)
    assert_equal [9.0, 10.0], v.subvector(tail).to_a
    assert_equal 1, tail.calls

    huge = CountingIndex.new(100)
    assert_raises(RangeError) { v.subvector(huge) }
    assert_equal 1, huge.calls

    offset = CountingIndex.new(1)
    n = CountingIndex.new(-2)
    assert_equal [2.0, 1.0], v.subvector(offset, n).to_a
    assert_equal 1, offset.calls
    assert_equal 1, n.calls

    stride = CountingIndex.new(2)
    stepped = v.subvector(0..8, stride)
    assert_equal 1, stride.calls
    assert_equal [1.0, 3.0, 5.0, 7.0, 9.0], stepped.to_a

    off = CountingIndex.new(1)
    step = CountingIndex.new(2)
    len = CountingIndex.new(3)
    with = v.subvector_with_stride(off, step, len)
    assert_equal 1, off.calls
    assert_equal 1, step.calls
    assert_equal 1, len.calls
    assert_equal [2.0, 4.0, 6.0], with.to_a
  end

  def test_submatrix_argument_forms
    m = GSL::Matrix[[1.0, 2.0, 3.0, 4.0],
                    [5.0, 6.0, 7.0, 8.0],
                    [9.0, 10.0, 11.0, 12.0]]

    whole = m.submatrix
    assert_equal [3, 4], [whole.size1, whole.size2]

    flat = CountingIndex.new(5)
    cell = m.submatrix(flat)
    assert_equal 1, flat.calls
    assert_equal [1, 1], [cell.size1, cell.size2]
    assert_in_delta 6.0, cell[0, 0], 1e-12
    past = CountingIndex.new(12)
    assert_raises(RangeError) { m.submatrix(past) }
    assert_equal 1, past.calls
    missing = CountingIndex.new(-13)
    assert_raises(RangeError) { m.submatrix(missing) }
    assert_equal 1, missing.calls

    assert_equal [3, 4], [m.submatrix(nil, nil).size1, m.submatrix(nil, nil).size2]
    cols = m.submatrix(nil, 1..2)
    assert_equal [3, 2], [cols.size1, cols.size2]
    assert_in_delta 2.0, cols[0, 0], 1e-12
    assert_in_delta 11.0, cols[2, 1], 1e-12

    col_index = CountingIndex.new(-1)
    col = m.submatrix(nil, col_index)
    assert_equal 1, col_index.calls
    assert_equal [4.0, 8.0, 12.0], col.to_a

    rows = m.submatrix(0..1, nil)
    assert_equal [2, 4], [rows.size1, rows.size2]
    both = m.submatrix(0..1, 1..2)
    assert_equal [2, 2], [both.size1, both.size2]
    assert_in_delta 2.0, both[0, 0], 1e-12
    assert_in_delta 7.0, both[1, 1], 1e-12

    row_index = CountingIndex.new(-1)
    row = m.submatrix(row_index, nil)
    assert_equal 1, row_index.calls
    assert_equal [9.0, 10.0, 11.0, 12.0], row.to_a

    partial_row = m.submatrix(1, 1..2)
    assert_equal [6.0, 7.0], partial_row.to_a

    corner_row = CountingIndex.new(-1)
    corner_col = CountingIndex.new(-1)
    corner = m.submatrix(corner_row, corner_col)
    assert_equal 1, corner_row.calls
    assert_equal 1, corner_col.calls
    assert_equal [1, 1], [corner.size1, corner.size2]
    assert_in_delta 12.0, corner[0, 0], 1e-12

    band = m.submatrix(nil, CountingIndex.new(1), CountingIndex.new(2))
    assert_equal [3, 2], [band.size1, band.size2]
    assert_in_delta 3.0, band[0, 1], 1e-12

    ranged = m.submatrix(0..1, CountingIndex.new(-2), CountingIndex.new(2))
    assert_equal [2, 2], [ranged.size1, ranged.size2]
    assert_in_delta 3.0, ranged[0, 0], 1e-12
    assert_in_delta 8.0, ranged[1, 1], 1e-12

    some_rows = m.submatrix(CountingIndex.new(1), CountingIndex.new(2), nil)
    assert_equal [2, 4], [some_rows.size1, some_rows.size2]
    assert_in_delta 5.0, some_rows[0, 0], 1e-12
    assert_in_delta 12.0, some_rows[1, 3], 1e-12

    row_slice = m.submatrix(CountingIndex.new(0), CountingIndex.new(2), 1..3)
    assert_equal [2, 3], [row_slice.size1, row_slice.size2]
    assert_in_delta 4.0, row_slice[0, 2], 1e-12

    window = m.submatrix(CountingIndex.new(0), CountingIndex.new(1),
                         CountingIndex.new(2), CountingIndex.new(2))
    assert_equal [2, 2], [window.size1, window.size2]
    assert_in_delta 2.0, window[0, 0], 1e-12
    assert_in_delta 7.0, window[1, 1], 1e-12

    tail = m.submatrix(CountingIndex.new(-1), CountingIndex.new(-2),
                       CountingIndex.new(1), CountingIndex.new(2))
    assert_equal [11.0, 12.0], [tail[0, 0], tail[0, 1]]

    assert_raises(RangeError) { m.submatrix(nil, 4) }
    assert_raises(RangeError) { m.submatrix(nil, -5) }
    assert_raises(RangeError) { m.submatrix(3, nil) }
    assert_raises(RangeError) { m.submatrix(-4, 0) }
    assert_raises(RangeError) { m.submatrix(nil, 3, 2) }
    assert_raises(RangeError) { m.submatrix(0, 5, nil) }
    assert_raises(RangeError) { m.submatrix(0, 0, 2, 5) }
    assert_raises(RangeError) { m.submatrix(2, 2, 2, 2) }
    assert_raises(RangeError) { m.submatrix(0..5, nil) }
    assert_raises(RangeError) { m.submatrix(nil, 0..4) }
    assert_raises(RangeError) { m.submatrix(1..0, nil) }
    assert_raises(RangeError) { m.submatrix(nil, 3..1) }
    assert_raises(ArgumentError) { m.submatrix(0, 2, "bad") }

    bad_length = CountingIndex.new(-1)
    assert_raises(RangeError) { m.submatrix(0, 0, bad_length, 1) }
    assert_equal 1, bad_length.calls
    bad_index = CountingIndex.new(9)
    assert_raises(RangeError) { m.submatrix(bad_index, 0, 1, 1) }
    assert_equal 1, bad_index.calls
    bad_col_length = CountingIndex.new(-2)
    assert_raises(RangeError) { m.submatrix(nil, 0, bad_col_length) }
    assert_equal 1, bad_col_length.calls

    im = GSL::Matrix::Int.alloc([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], 3, 4)
    isub = im.submatrix(CountingIndex.new(-1), CountingIndex.new(1),
                        CountingIndex.new(1), CountingIndex.new(2))
    assert_equal [1, 2], [isub.size1, isub.size2]
    assert_equal 10, isub[0, 0]
    assert_equal 11, isub[0, 1]
    assert_raises(RangeError) { im.submatrix(0, 0, 4, 1) }
    assert_raises(RangeError) { im.submatrix(nil, CountingIndex.new(4)) }
  end

  def test_views_without_a_block_accept_only_a_safe_stride
    cs = GSL::Cheb.alloc(8)
    cs.init(GSL::Function.alloc { |x| x }, -1.0, 1.0)

    coef = cs.coef
    assert_operator coef.size, :>, 1
    assert_equal 1, coef.stride
    coef.stride = 1
    assert_equal 1, coef.stride
    assert_kind_of Float, coef[0]
    assert_raises(RangeError) { coef.stride = 2 }
    assert_equal 1, coef.stride
    assert_kind_of Float, coef[-1]

    samples = cs.f
    samples.stride = 1
    assert_equal 1, samples.stride
    assert_raises(RangeError) { samples.stride = 3 }
    assert_kind_of Float, samples[0]

    hist = GSL::Histogram.alloc(4, 0.0, 4.0)
    edges = hist.range
    edges.stride = 1
    assert_equal 1, edges.stride
    assert_kind_of Float, edges[0]
    assert_raises(RangeError) { edges.stride = 2 }
    assert_equal 1, edges.stride
  end
end
