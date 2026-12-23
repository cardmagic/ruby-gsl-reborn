require 'test_helper'

# GSL 2.5 added gsl_sf_sin_pi and gsl_sf_cos_pi, which evaluate
# sin(pi*x) and cos(pi*x) with argument reduction. The bindings are
# registered only when the linked GSL is at least 2.5, so this file
# omits itself on older GSL.
class SfTrigPiTest < GSL::TestCase
  def setup
    omit 'sin_pi and cos_pi require GSL 2.5' unless gsl_version_at_least?(2, 5)
  end

  def test_sin_pi_values
    assert_equal 0.0, GSL::Sf.sin_pi(0.0)
    assert_equal 0.0, GSL::Sf.sin_pi(1.0)
    assert_equal 1.0, GSL::Sf.sin_pi(0.5)
    assert_equal(-1.0, GSL::Sf.sin_pi(-0.5))
  end

  def test_cos_pi_values
    assert_equal 1.0, GSL::Sf.cos_pi(0.0)
    assert_equal 0.0, GSL::Sf.cos_pi(0.5)
    assert_equal(-1.0, GSL::Sf.cos_pi(1.0))
  end

  def test_sin_pi_e_values
    r = GSL::Sf.sin_pi_e(0.5)
    assert_equal 1.0, r.val
    refute r.err < 0.0
  end

  def test_cos_pi_e_values
    r = GSL::Sf.cos_pi_e(0.5)
    assert_equal 0.0, r.val
    refute r.err < 0.0
  end

  def test_integer_inputs
    assert_equal 0.0, GSL::Sf.sin_pi(1)
    assert_equal 0.0, GSL::Sf.sin_pi(2)
    assert_equal 1.0, GSL::Sf.cos_pi(0)
    assert_equal(-1.0, GSL::Sf.cos_pi(1))
  end

  def test_non_numeric_input_raises_type_error
    assert_raise(TypeError) { GSL::Sf.sin_pi('x') }
    assert_raise(TypeError) { GSL::Sf.cos_pi_e(nil) }
  end

  def test_wrong_arity_raises_argument_error
    assert_raise(ArgumentError) { GSL::Sf.sin_pi(1.0, 2.0) }
    assert_raise(ArgumentError) { GSL::Sf.cos_pi_e() }
  end
end