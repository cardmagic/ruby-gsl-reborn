require 'test_helper'

class SplineTest < GSL::TestCase
  def setup
    @x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    @y = GSL::Vector.alloc(1.0, 4.0, 9.0)
    @spline = GSL::Spline.alloc('cspline', @x.size)
    @spline.init(@x, @y)
  end

  def test_find_rejects_short_vector
    [0, 1].each do |n|
      assert_raise(ArgumentError) { @spline.find(GSL::Vector.alloc(n), 0.0) }
      assert_raise(ArgumentError) { @spline.accel_find(GSL::Vector.alloc(n), 0.0) }
    end
  end

  def test_find_rejects_non_contiguous_vector
    base = GSL::Vector.alloc(*(0...6).map(&:to_f))
    strided = base.subvector(0, 2, 3)
    reversed = base.subvector(5, -1, 3)
    assert_raise(ArgumentError, 'strided') { @spline.find(strided, 1.5) }
    assert_raise(ArgumentError, 'strided accel') { @spline.accel.find(strided, 1.5) }
    assert_raise(ArgumentError, 'reversed') { @spline.find(reversed, 1.5) }
    assert_raise(ArgumentError, 'reversed accel') { @spline.accel.find(reversed, 1.5) }
  end

  def test_find_returns_interval_index
    assert_equal 0, @spline.find(@x, 0.5)
    assert_equal 1, @spline.find(@x, 1.5)
    assert_equal 1, @spline.find(@x, 2.0)
  end

  def test_find_resets_stale_accel_cache_for_shorter_vector
    assert_equal 1, @spline.find(@x, 2.0)
    two = GSL::Vector.alloc(0.0, 1.0)
    assert_equal 0, @spline.find(two, 0.5)
    assert_equal 1, @spline.accel_find(@x, 2.0)
    assert_equal 0, @spline.accel_find(two, 0.5)
  end

  def test_find_on_longer_vector_does_not_poison_eval
    expected = @spline.eval(0.5)
    long_x = GSL::Vector.alloc(*(0...10).map(&:to_f))
    assert_equal 8, @spline.find(long_x, 8.5)
    assert_rel @spline.eval(0.5), expected, 1e-12, 'eval after longer-vector find'
    assert_equal 8, @spline.accel.find(long_x, 8.5)
    assert_rel @spline.eval(0.5), expected, 1e-12, 'eval after longer-vector accel find'
  end

  def test_find_accepts_object_with_to_f
    holder = [GSL::Vector.alloc(0.0, 1.0, 2.0)]
    x = Object.new
    x.define_singleton_method(:to_f) do
      GC.start(full_mark: true, immediate_sweep: true)
      1.5
    end
    assert_equal 1, @spline.find(holder.pop, x)
  end

  def test_accel_outlives_spline
    spline = GSL::Spline.alloc('cspline', @x.size)
    spline.init(@x, @y)
    accel = spline.accel
    spline_ref = WeakRef.new(spline)
    spline = nil
    collect_garbage
    assert spline_ref.weakref_alive?, 'parent was collected while its accel was reachable'
    assert_equal 1, accel.find(@x, 1.5)
  end

  def test_parent_survives_accel_wrapper_collection
    accel_ref = weakref_from_short_lived_thread { @spline.accel }
    collect_garbage
    refute accel_ref.weakref_alive?, 'accel wrapper was not collected'
    assert_equal 1, @spline.find(@x, 1.5)
  end

  def test_alloc_rejects_unequal_lengths
    assert_raise(ArgumentError) do
      GSL::Spline.alloc('cspline', GSL::Vector.alloc(0.0, 1.0, 2.0), GSL::Vector.alloc(1.0, 4.0))
    end
    assert_raise(ArgumentError) do
      GSL::Spline.alloc('cspline', GSL::Vector.alloc(0.0, 1.0), GSL::Vector.alloc(1.0, 4.0, 9.0))
    end
    assert_raise(ArgumentError) do
      GSL::Spline.alloc('cspline', GSL::Vector.alloc(0), GSL::Vector.alloc(1.0, 4.0, 9.0))
    end
  end

  def test_alloc_accepts_matching_lengths
    x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    y = GSL::Vector.alloc(1.0, 4.0, 9.0)
    expected = @spline.eval(0.5)
    assert_rel expected, GSL::Spline.alloc('cspline', x, y).eval(0.5), 1e-12, 'alloc'
    assert_rel expected, GSL::Spline.alloc('cspline', x, y, 3).eval(0.5), 1e-12,
               'matching explicit size'
  end

  def test_alloc_rejects_conflicting_size
    x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    y = GSL::Vector.alloc(1.0, 4.0, 9.0)
    assert_raise(ArgumentError) { GSL::Spline.alloc('cspline', x, y, 4) }
    assert_raise(ArgumentError) { GSL::Spline.alloc('cspline', 4, x, y) }
  end

  def test_alloc_rejects_non_contiguous_vectors
    base = GSL::Vector.alloc(1.0, 2.0, 3.0, 4.0, 5.0, 6.0)
    strided = base.subvector(0, 2, 3)
    assert_raise(ArgumentError) { GSL::Spline.alloc('cspline', strided, @y) }
    assert_raise(ArgumentError) { GSL::Spline.alloc('cspline', @x, strided) }
  end

  def test_init_rejects_mismatched_lengths
    assert_raise(ArgumentError) { @spline.init(@x, GSL::Vector.alloc(1.0, 4.0)) }
    assert_raise(ArgumentError) { @spline.init(@x, GSL::Vector.alloc(1.0, 4.0, 9.0, 16.0)) }
    assert_raise(ArgumentError) { @spline.init(@x.to_a, [1.0, 4.0]) }
    assert_raise(ArgumentError) { @spline.init(@x.to_a, [1.0, 4.0, 9.0, 16.0]) }
    assert_raise(ArgumentError) { @spline.init([0.0, 1.0], [1.0, 4.0]) }
    assert_raise(ArgumentError) do
      @spline.init(GSL::Vector.alloc(0.0, 1.0), GSL::Vector.alloc(1.0, 4.0))
    end
    assert_raise(ArgumentError) { @spline.init(GSL::Vector.alloc(0), @y) }
    assert_raise(ArgumentError) { @spline.init([], []) }
  end

  def test_init_accepts_arrays_and_vectors
    expected = @spline.eval(0.5)
    @spline.init(@x.to_a, @y.to_a)
    assert_rel expected, @spline.eval(0.5), 1e-12, 'array input'
    @spline.init(@x, @y)
    assert_rel expected, @spline.eval(0.5), 1e-12, 'vector input'
  end

  def test_init_accepts_contiguous_views
    expected = @spline.eval(0.5)
    xbase = GSL::Vector.alloc(0.0, 1.0, 2.0, 5.0)
    ybase = GSL::Vector.alloc(1.0, 4.0, 9.0, 10.0)
    xview = xbase.subvector(0, 1, 3)
    yview = ybase.subvector(0, 1, 3)
    assert_kind_of GSL::Vector::View, xview
    @spline.init(xview, yview)
    assert_rel expected, @spline.eval(0.5), 1e-12, 'contiguous view input'
  end

  def test_init_rejects_non_contiguous_views
    base = GSL::Vector.alloc(1.0, 2.0, 3.0, 4.0, 5.0, 6.0)
    strided = base.subvector(0, 2, 3)
    assert_raise(ArgumentError) { @spline.init(strided, @y) }
    assert_raise(ArgumentError) { @spline.init(@x, strided) }
  end

  def test_init_releases_temporaries_on_array_element_error
    expected = @spline.eval(0.5)
    assert_raise(TypeError) { @spline.init([0.0, 1.0, '2.0'], @y) }
    assert_raise(TypeError) { @spline.init(@x.to_a, [1.0, '4.0', 9.0]) }
    assert_rel expected, @spline.eval(0.5), 1e-12, 'spline remains usable'
  end

  def test_init_rejects_mismatched_narray_lengths
    omit 'NArray support not compiled in' unless GSL.have_narray?
    expected = @spline.eval(0.5)
    x = NArray.to_na([0.0, 1.0, 2.0])
    assert_raise(ArgumentError) { @spline.init(x, NArray.to_na([1.0, 4.0])) }
    assert_raise(ArgumentError) { @spline.init(x, NArray.to_na([1.0, 4.0, 9.0, 16.0])) }
    @spline.init(x, NArray.to_na([1.0, 4.0, 9.0]))
    assert_rel expected, @spline.eval(0.5), 1e-12, 'narray input'
  end

  def test_init_rejects_non_dfloat_narray
    omit 'NArray support not compiled in' unless GSL.have_narray?
    assert_raise(TypeError) { @spline.init(NArray.int(3).fill(1), @y) }
    assert_raise(TypeError) { @spline.init(@x, NArray.int(3).fill(4)) }
  end
end
