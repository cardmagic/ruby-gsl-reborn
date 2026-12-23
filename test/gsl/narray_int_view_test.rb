require 'test_helper'
require 'weakref'

# NArray-backed integer views wrap a gsl_vector_int_view over memory the
# NArray owns. Without NArray support compiled in these checks are omitted,
# like the other NArray-gated tests.
class NArrayIntViewTest < GSL::TestCase
  def test_to_gv_int_view_returns_view_over_narray_data
    omit 'NArray support not compiled in' unless GSL.have_narray?
    na = NArray.int(3).fill(7)
    v = na.to_gv_int_view
    assert_instance_of GSL::Vector::Int::View, v
    assert_equal [7, 7, 7], v.to_a
  end

  def test_singleton_to_gv_view_builds_int_view
    omit 'NArray support not compiled in' unless GSL.have_narray?
    na = NArray.int(3).fill(7)
    v = GSL::Vector::Int.to_gv_view(na)
    assert_instance_of GSL::Vector::Int::View, v
    assert_equal [7, 7, 7], v.to_a
  end

  def test_int_view_writes_through_to_narray
    omit 'NArray support not compiled in' unless GSL.have_narray?
    na = NArray.int(3).fill(7)
    v = na.to_gv_int_view
    v[0] = 42
    assert_equal 42, na[0]
  end

  def test_to_gv_int_view_rejects_float_narray
    omit 'NArray support not compiled in' unless GSL.have_narray?
    na = NArray.float(3).fill(7.0)
    assert_raise(TypeError) { na.to_gv_int_view }
  end

  # The view borrows the NArray buffer, so the parent NArray must outlive the
  # view; retention goes through the __gsl_parent__ ivar (pattern mirrors
  # view_lifetime_test.rb).
  def test_int_view_retains_narray_across_gc
    omit 'NArray support not compiled in' unless GSL.have_narray?
    na = NArray.int(3).fill(7)
    v = na.to_gv_int_view
    parent_ref = WeakRef.new(na)
    na = nil
    2.times do
      GC.start(full_mark: true, immediate_sweep: true)
    end
    assert parent_ref.weakref_alive?, "NArray was collected while the int view was reachable"
    assert_equal [7, 7, 7], v.to_a
  end
end
