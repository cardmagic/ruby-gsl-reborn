require 'test_helper'

class InterpAllocTest < GSL::TestCase
  def setup
    @x = [0, 1, 2, 3, 4].to_gv
    @y = [0, 1, 2, 3, 4].to_gv
  end

  def with_gc_stress
    GC.stress = true
    yield
  ensure
    GC.stress = false
  end

  def assert_linear_sample(interp, x_new)
    value = interp.eval(@x, @y, x_new)
    case value
    when GSL::Vector
      assert_equal 1, value.size
      assert_in_delta 3.5, value[0], 1e-12
    when Array
      assert_in_delta 3.5, value[0], 1e-12
    else
      assert_in_delta 3.5, value, 1e-12
    end
    deriv = interp.eval_deriv(@x, @y, 1.5)
    assert_in_delta 1.0, deriv, 1e-12
  end

  def test_alloc_size_then_init_and_eval
    interp = GSL::Interp.alloc('linear', @x.size)
    interp.init(@x, @y)
    assert_linear_sample(interp, 3.5)
    assert_linear_sample(interp, [3.5].to_gv)
  end

  def test_alloc_size_then_eval_initializes
    interp = GSL::Interp.alloc('linear', @x.length)
    y_new = interp.eval(@x, @y, [3.5].to_gv)
    assert_instance_of GSL::Vector, y_new
    assert_in_delta 3.5, y_new[0], 1e-12
    assert_in_delta 1.0, interp.eval_deriv(@x, @y, 2.25), 1e-12
  end

  def test_alloc_with_data_then_eval
    interp = GSL::Interp.alloc('linear', @x, @y)
    assert_linear_sample(interp, 3.5)
    assert_in_delta 2.0, interp.eval_integ(@x, @y, 0.0, 2.0), 1e-12
  end

  def test_cspline_alloc_size_and_with_data
    # A straight line is reproduced by a natural cubic spline.
    ys = [0, 2, 4, 6, 8].to_gv
    sized = GSL::Interp.alloc('cspline', @x.size)
    sized.init(@x, ys)
    loaded = GSL::Interp.alloc('cspline', @x, ys)
    [1.5, 2.5, 3.25].each do |x|
      from_init = sized.eval(@x, ys, x)
      from_alloc = loaded.eval(@x, ys, x)
      assert_in_delta 2.0 * x, from_init, 1e-10
      assert_in_delta from_init, from_alloc, 1e-12
    end
  end

  def test_domain_error_is_deterministic
    interp = GSL::Interp.alloc('linear', @x, @y)
    assert_raises(GSL::ERROR::EDOM) { interp.eval(@x, @y, 100.0) }
    assert_raises(GSL::ERROR::EDOM) { interp.eval_e(@x, @y, -1.0) }
  end

  def test_alloc_and_eval_under_gc_stress
    with_gc_stress do
      3.times do
        sized = GSL::Interp.alloc('linear', @x.size)
        sized.init(@x, @y)
        assert_linear_sample(sized, [3.5].to_gv)

        implicit = GSL::Interp.alloc('linear', @x.length)
        values = implicit.eval(
          [0, 1, 2, 3, 4].to_gv,
          [0, 1, 2, 3, 4].to_gv,
          [3.5, 2.5]
        )
        assert_in_delta 3.5, values[0], 1e-12
        assert_in_delta 2.5, values[1], 1e-12

        loaded = GSL::Interp.alloc('linear', @x, @y)
        assert_linear_sample(loaded, 3.5)
      end
    end
  end
end
