require 'test_helper'

# GSL 2.9 added gsl_sf_log1p, gsl_sf_log1p_e, gsl_sf_log1pmx, and
# gsl_sf_log1pmx_e, the accurate replacements for the deprecated
# gsl_sf_log_1plusx and gsl_sf_log_1plusx_mx. The bindings are
# registered only when the linked GSL is at least 2.9, so this
# file omits itself on older GSL.
class SfLog29Test < GSL::TestCase
  def setup
    omit 'log1p, log1p_e, log1pmx and log1pmx_e require GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  def test_log1p_values
    assert_abs GSL::Sf.log1p(0.0), 0.0, 1e-15, 'log1p(0)'
    assert_rel GSL::Sf.log1p(1.0), Math.log(2.0), 1e-15, 'log1p(1)'
    assert_rel GSL::Sf.log1p(-0.5), Math.log(0.5), 1e-15, 'log1p(-0.5)'
  end

  def test_log1p_small_x_keeps_precision
    # log1p(x) = x - x^2/2 + ... resolves the first-order term for
    # small x, where log(1 + x) would round 1 + x toward 1.0 and
    # lose it.
    x = 1e-12
    assert_rel GSL::Sf.log1p(x), x, 1e-6, 'log1p(1e-12) first-order term'
  end

  def test_log1p_matches_log_1plusx
    # On GSL >= 2.9 the log_1plusx wrapper routes to gsl_sf_log1p
    # (HAVE_GSL_SF_LOG1P), so this guards the binding and
    # registration wiring; numeric references live in
    # test_log1p_values.
    [1e-12, 1e-6, 0.5, 2.0, -0.5].each do |x|
      assert_rel GSL::Sf.log1p(x), GSL::Sf.log_1plusx(x), 1e-15,
                 "log1p(#{x}) vs log_1plusx(#{x})"
    end
  end

  def test_log1p_e
    r = GSL::Sf.log1p_e(0.5)
    assert_kind_of GSL::Sf::Result, r
    assert_rel r.val, GSL::Sf.log1p(0.5), 1e-12, 'log1p_e(0.5).val'
    refute r.err < 0.0
  end

  def test_log1pmx_values
    assert_abs GSL::Sf.log1pmx(0.0), 0.0, 1e-15, 'log1pmx(0)'
    assert_rel GSL::Sf.log1pmx(1.0), Math.log(2.0) - 1.0, 1e-15, 'log1pmx(1)'
    assert_rel GSL::Sf.log1pmx(-0.5), Math.log(0.5) + 0.5, 1e-15, 'log1pmx(-0.5)'
  end

  def test_log1pmx_small_x_keeps_precision
    # log1pmx(x) = -x^2/2 + x^3/3 - ... keeps the leading term for
    # small x, where log(1 + x) - x would cancel to zero. 1e-8 is
    # small enough that the rounding of 1 + x alone dominates a naive
    # implementation, so the check still discriminates.
    x = 1e-8
    assert_rel GSL::Sf.log1pmx(x), -x * x / 2.0, 1e-3, 'log1pmx(1e-8) leading term'
  end

  def test_log1pmx_matches_log_1plusx_mx
    # On GSL >= 2.9 the log_1plusx_mx wrapper routes to
    # gsl_sf_log1pmx (HAVE_GSL_SF_LOG1PMX), so this guards the
    # binding and registration wiring; numeric references live in
    # test_log1pmx_values.
    [1e-6, 0.5, 2.0, -0.5].each do |x|
      assert_rel GSL::Sf.log1pmx(x), GSL::Sf.log_1plusx_mx(x), 1e-15,
                 "log1pmx(#{x}) vs log_1plusx_mx(#{x})"
    end
  end

  def test_log1pmx_e
    r = GSL::Sf.log1pmx_e(0.5)
    assert_kind_of GSL::Sf::Result, r
    assert_rel r.val, GSL::Sf.log1pmx(0.5), 1e-12, 'log1pmx_e(0.5).val'
    refute r.err < 0.0
  end

  def test_integer_inputs
    assert_rel GSL::Sf.log1p(1), Math.log(2.0), 1e-15, 'log1p(Integer)'
    assert_rel GSL::Sf.log1pmx(1), Math.log(2.0) - 1.0, 1e-15, 'log1pmx(Integer)'
    assert_rel GSL::Sf.log1p_e(1).val, Math.log(2.0), 1e-12, 'log1p_e(Integer).val'
    assert_rel GSL::Sf.log1pmx_e(1).val, Math.log(2.0) - 1.0, 1e-12, 'log1pmx_e(Integer).val'
  end

  def test_invalid_input_raises
    assert_raise(TypeError) { GSL::Sf.log1p('x') }
    assert_raise(TypeError) { GSL::Sf.log1p_e(nil) }
    assert_raise(TypeError) { GSL::Sf.log1pmx('x') }
    assert_raise(TypeError) { GSL::Sf.log1pmx_e(nil) }
  end

  def test_wrong_arity_raises_argument_error
    assert_raise(ArgumentError) { GSL::Sf.log1p(1.0, 2.0) }
    assert_raise(ArgumentError) { GSL::Sf.log1p_e() }
    assert_raise(ArgumentError) { GSL::Sf.log1pmx(1.0, 2.0) }
    assert_raise(ArgumentError) { GSL::Sf.log1pmx_e() }
  end
end