require 'test_helper'
require 'weakref'

class SplineTest < GSL::TestCase
  def setup
    @x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    @y = GSL::Vector.alloc(1.0, 4.0, 9.0)
    @spline = GSL::Spline.alloc('cspline', @x.size)
    @spline.init(@x, @y)
  end

  def collect_garbage
    3.times do
      GC.start(full_mark: true, immediate_sweep: true)
      Array.new(32) { GSL::Vector.alloc(16).set_all(1.0) }
    end
  end

  # Run the C call on a short-lived thread so no stale VALUE stays on the
  # calling thread's stack: Ruby 3.2 x86_64 Linux scans the stack
  # conservatively and can otherwise keep the wrapper alive past GC.
  def build_accel_ref(spline)
    ref = nil
    Thread.new { ref = WeakRef.new(spline.accel) }.join
    ref
  end

  def test_find_rejects_short_vector
    [0, 1].each do |n|
      assert_raise(ArgumentError) { @spline.find(GSL::Vector.alloc(n), 0.0) }
      assert_raise(ArgumentError) { @spline.accel_find(GSL::Vector.alloc(n), 0.0) }
    end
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
    accel_ref = build_accel_ref(@spline)
    collect_garbage
    refute accel_ref.weakref_alive?, 'accel wrapper was not collected'
    assert_equal 1, @spline.find(@x, 1.5)
  end
end
