require 'test_helper'

# GSL 2.9 added gsl_sf_erfcx and gsl_sf_erfcx_e, the scaled
# complementary error function erfcx(x) = exp(x^2) * erfc(x),
# which avoids the underflow of erfc for large positive x. The
# bindings are registered only when the linked GSL is at least
# 2.9, so this file omits itself on older GSL.
class SfErfcxTest < GSL::TestCase
  def setup
    omit 'erfcx and erfcx_e require GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  def test_erfcx_values
    assert_rel GSL::Sf.erfcx(0.0), 1.0, 1e-15, 'erfcx(0)'
    assert_rel GSL::Sf.erfcx(1.0), Math.exp(1.0) * GSL::Sf.erfc(1.0), 1e-12, 'erfcx(1)'
    assert_rel GSL::Sf.erfcx(-1.0), Math.exp(1.0) * GSL::Sf.erfc(-1.0), 1e-12, 'erfcx(-1)'
  end

  def test_erfcx_large_positive_does_not_underflow
    # erfc(100.0) underflows to zero, but erfcx(100.0) stays
    # finite and matches its asymptote 1 / (sqrt(pi) * x).
    x = 100.0
    v = GSL::Sf.erfcx(x)
    assert v > 0.0, 'erfcx(100) should not underflow'
    assert_rel v, 1.0 / (Math.sqrt(Math::PI) * x), 1e-4, 'erfcx(100) asymptote'
  end

  def test_erfcx_e_values
    r = GSL::Sf.erfcx_e(1.0)
    assert_rel r.val, GSL::Sf.erfcx(1.0), 1e-12, 'erfcx_e(1).val'
    refute r.err < 0.0
  end

  def test_integer_inputs
    assert_rel GSL::Sf.erfcx(1), GSL::Sf.erfcx(1.0), 1e-15, 'erfcx(Integer)'
    r = GSL::Sf.erfcx_e(1)
    assert_rel r.val, GSL::Sf.erfcx(1.0), 1e-12, 'erfcx_e(Integer).val'
  end

  def test_non_numeric_input_raises_type_error
    assert_raise(TypeError) { GSL::Sf.erfcx('x') }
    assert_raise(TypeError) { GSL::Sf.erfcx_e(nil) }
  end

  def test_wrong_arity_raises_argument_error
    assert_raise(ArgumentError) { GSL::Sf.erfcx(1.0, 2.0) }
    assert_raise(ArgumentError) { GSL::Sf.erfcx_e() }
  end
end