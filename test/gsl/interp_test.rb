require 'test_helper'

class InterpTest < GSL::TestCase

  def test_bsearch
    x_array = GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0, 4.0)

    res = GSL::Interp.bsearch(x_array, 1.5, 0, 4)
    refute res != 1, 'simple bsearch'

    res = x_array.bsearch(4.0, 0, 4)
    refute res != 3, 'upper endpoint bsearch'

    res = GSL::Interp.bsearch(x_array, 0.0, 0, 4)
    refute res != 0, 'lower endpoint bsearch'

    res = GSL::Interp.bsearch(x_array, 2.0, 0, 4)
    refute res != 2, 'degenerate bsearch'

    res = GSL::Interp.bsearch(x_array, 10.0, 0, 4)
    refute res != 3, 'out of bounds bsearch +'

    res = GSL::Interp.bsearch(x_array, -10.0, 0, 4)
    refute res != 0, 'out of bounds bsearch -'
  end

  def test_find_rejects_short_vector
    interp = GSL::Interp.alloc('linear', 2)
    [0, 1].each do |n|
      assert_raise(ArgumentError) { interp.find(GSL::Vector.alloc(n), 0.0) }
      assert_raise(ArgumentError) { interp.accel.find(GSL::Vector.alloc(n), 0.0) }
    end
  end

  def test_find_rejects_non_contiguous_vector
    interp = GSL::Interp.alloc('linear', 3)
    base = GSL::Vector.alloc(*(0...6).map(&:to_f))
    strided = base.subvector(0, 2, 3)
    reversed = base.subvector(5, -1, 3)
    assert_raise(ArgumentError, 'strided') { interp.find(strided, 3.5) }
    assert_raise(ArgumentError, 'strided accel') { interp.accel.find(strided, 3.5) }
    assert_raise(ArgumentError, 'reversed') { interp.find(reversed, 3.5) }
    assert_raise(ArgumentError, 'reversed accel') { interp.accel.find(reversed, 3.5) }
  end

  def test_find_returns_interval_index
    x_array = GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0, 4.0)
    interp = GSL::Interp.alloc('linear', x_array.size)
    assert_equal 0, interp.find(x_array, 0.0)
    assert_equal 1, interp.find(x_array, 1.5)
    assert_equal 1, interp.accel.find(x_array, 1.5)
    assert_equal 3, interp.find(x_array, 3.5)
  end

  def test_find_resets_stale_accel_cache_for_shorter_vector
    five = GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0, 4.0)
    interp = GSL::Interp.alloc('linear', five.size)
    assert_equal 3, interp.find(five, 3.5)
    two = GSL::Vector.alloc(0.0, 1.0)
    assert_equal 0, interp.find(two, 0.5)
    assert_equal 3, interp.find(five, 3.5)
    assert_equal 0, interp.accel.find(two, 0.5)
  end

  def test_find_on_longer_vector_does_not_poison_eval
    x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    y = GSL::Vector.alloc(0.0, 1.0, 2.0)
    interp = GSL::Interp.alloc('linear', x.size)
    interp.init(x, y)
    long_x = GSL::Vector.alloc(*(0...10).map(&:to_f))
    assert_equal 8, interp.find(long_x, 8.5)
    assert_rel 0.5, interp.eval(x, y, 0.5), 1e-12, 'eval after longer-vector find'
    assert_equal 8, interp.accel.find(long_x, 8.5)
    assert_rel 0.5, interp.eval(x, y, 0.5), 1e-12, 'eval after longer-vector accel find'
  end

  def test_accel_outlives_interp
    interp = GSL::Interp.alloc('linear', 5)
    accel = interp.accel
    interp_ref = WeakRef.new(interp)
    interp = nil
    collect_garbage
    assert interp_ref.weakref_alive?, 'parent was collected while its accel was reachable'
    x_array = GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0, 4.0)
    assert_equal 1, accel.find(x_array, 1.5)
  end

  def test_parent_survives_accel_wrapper_collection
    x_array = GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0, 4.0)
    interp = GSL::Interp.alloc('linear', x_array.size)
    accel_ref = weakref_from_short_lived_thread { interp.accel }
    collect_garbage
    refute accel_ref.weakref_alive?, 'accel wrapper was not collected'
    assert_equal 1, interp.find(x_array, 1.5)
  end

end
