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
end
