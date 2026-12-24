require 'test_helper'

# GSL 2.9 added gsl_sf_exp2 and gsl_sf_exp2_e, the base-2
# exponential 2**x with GSL error semantics. The bindings are
# registered only when the linked GSL is at least 2.9, so this
# file omits itself on older GSL.
class SfExp2Test < GSL::TestCase
  def setup
    omit 'exp2 and exp2_e require GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  def test_exp2_values
    assert_rel GSL::Sf.exp2(0.0), 1.0, 1e-15, 'exp2(0)'
    assert_rel GSL::Sf.exp2(1.0), 2.0, 1e-15, 'exp2(1)'
    assert_rel GSL::Sf.exp2(3.0), 8.0, 1e-15, 'exp2(3)'
    assert_rel GSL::Sf.exp2(-1.0), 0.5, 1e-15, 'exp2(-1)'
    assert_rel GSL::Sf.exp2(0.5), Math.sqrt(2.0), 1e-15, 'exp2(0.5)'
  end

  def test_exp2_matches_exp_of_x_times_ln2
    # exp2(x) = exp(x * ln 2); cross-check against the separately
    # implemented GSL::Sf.exp at several points.
    [0.25, 1.0, -2.0, 7.5].each do |x|
      assert_rel GSL::Sf.exp2(x), GSL::Sf.exp(x * Math.log(2.0)), 1e-12,
                 "exp2(#{x}) vs exp(x ln 2)"
    end
  end

  def test_exp2_e_values
    r = GSL::Sf.exp2_e(3.0)
    assert_kind_of GSL::Sf::Result, r
    assert_rel r.val, GSL::Sf.exp2(3.0), 1e-12, 'exp2_e(3).val'
    refute r.err < 0.0
  end

  def test_integer_inputs
    assert_rel GSL::Sf.exp2(3), GSL::Sf.exp2(3.0), 1e-15, 'exp2(Integer)'
    r = GSL::Sf.exp2_e(3)
    assert_rel r.val, GSL::Sf.exp2(3.0), 1e-12, 'exp2_e(Integer).val'
  end

  def test_non_numeric_input_raises_type_error
    assert_raise(TypeError) { GSL::Sf.exp2('x') }
    assert_raise(TypeError) { GSL::Sf.exp2_e(nil) }
  end

  def test_wrong_arity_raises_argument_error
    assert_raise(ArgumentError) { GSL::Sf.exp2(1.0, 2.0) }
    assert_raise(ArgumentError) { GSL::Sf.exp2_e() }
  end
end