require 'test_helper'

# GSL 2.9 added gsl_sf_beta_inc_Q, gsl_sf_beta_inc_Q_e,
# gsl_sf_lngamma1p, and gsl_sf_lngamma1p_e. beta_inc_Q is the
# complement of the normalized incomplete beta function, and
# lngamma1p computes log(Gamma(1+x)) accurately for small x,
# where lngamma(1+x) would lose precision. The bindings are
# registered only when the linked GSL is at least 2.9, so this
# file omits itself on older GSL.
class SfGamma29Test < GSL::TestCase
  def setup
    omit 'beta_inc_Q, beta_inc_Q_e, lngamma1p and lngamma1p_e require GSL 2.9' unless gsl_version_at_least?(2, 9)
  end

  def test_beta_inc_Q_is_complement_of_beta_inc
    [[2.0, 3.0, 0.25], [0.5, 0.5, 0.7], [5.0, 2.0, 0.9], [1.0, 1.0, 0.5]].each do |a, b, x|
      sum = GSL::Sf.beta_inc(a, b, x) + GSL::Sf.beta_inc_Q(a, b, x)
      assert_rel sum, 1.0, 1e-12,
                 "beta_inc(#{a}, #{b}, #{x}) + beta_inc_Q(#{a}, #{b}, #{x})"
    end
  end

  def test_beta_inc_Q_boundaries
    assert_rel GSL::Sf.beta_inc_Q(2.0, 3.0, 0.0), 1.0, 1e-15, 'beta_inc_Q(a, b, 0)'
    assert_abs GSL::Sf.beta_inc_Q(2.0, 3.0, 1.0), 0.0, 1e-15, 'beta_inc_Q(a, b, 1)'
  end

  def test_beta_inc_Q_symmetric_point
    # I_0.5(0.5, 0.5) = 0.5 by symmetry of the arcsine distribution,
    # so beta_inc_Q(0.5, 0.5, 0.5) = 1 - 0.5 = 0.5.
    assert_rel GSL::Sf.beta_inc_Q(0.5, 0.5, 0.5), 0.5, 1e-12, 'beta_inc_Q(0.5, 0.5, 0.5)'
  end

  def test_beta_inc_Q_e
    r = GSL::Sf.beta_inc_Q_e(2.0, 3.0, 0.25)
    assert_kind_of GSL::Sf::Result, r
    assert_rel r.val, GSL::Sf.beta_inc_Q(2.0, 3.0, 0.25), 1e-12, 'beta_inc_Q_e(2, 3, 0.25).val'
    refute r.err < 0.0
  end

  def test_lngamma1p_values
    assert_abs GSL::Sf.lngamma1p(0.0), 0.0, 1e-15, 'lngamma1p(0)'
    # Gamma(2) = 1 and Gamma(3) = 2.
    assert_abs GSL::Sf.lngamma1p(1.0), 0.0, 1e-12, 'lngamma1p(1)'
    assert_rel GSL::Sf.lngamma1p(2.0), Math.log(2.0), 1e-12, 'lngamma1p(2)'
  end

  def test_lngamma1p_matches_lngamma_away_from_zero
    [-0.5, 0.5, 1.0, 2.0, 5.0, 10.0].each do |x|
      assert_rel GSL::Sf.lngamma1p(x), GSL::Sf.lngamma(1.0 + x), 1e-12,
                 "lngamma1p(#{x}) vs lngamma(1 + #{x})"
    end
  end

  def test_lngamma1p_small_x_keeps_precision
    # log(Gamma(1+x)) = -gamma*x + O(x^2) as x approaches 0, where
    # gamma is the Euler-Mascheroni constant. lngamma1p resolves the
    # first-order term even when 1+x would round to 1.0 in double
    # precision, so lngamma(1+x) cannot compute it at all.
    x = 1e-15
    assert_rel GSL::Sf.lngamma1p(x), -0.5772156649015329 * x, 1e-3,
               'lngamma1p(1e-15) first-order term'
  end

  def test_lngamma1p_e
    r = GSL::Sf.lngamma1p_e(0.5)
    assert_kind_of GSL::Sf::Result, r
    assert_rel r.val, GSL::Sf.lngamma1p(0.5), 1e-12, 'lngamma1p_e(0.5).val'
    refute r.err < 0.0
  end

  def test_integer_inputs
    assert_rel GSL::Sf.beta_inc_Q(2, 3, 0), 1.0, 1e-15, 'beta_inc_Q(Integers)'
    assert_abs GSL::Sf.beta_inc_Q_e(2, 3, 1).val, 0.0, 1e-15, 'beta_inc_Q_e(Integers).val'
    assert_rel GSL::Sf.lngamma1p(2), Math.log(2.0), 1e-12, 'lngamma1p(Integer)'
    assert_rel GSL::Sf.lngamma1p_e(2).val, Math.log(2.0), 1e-12, 'lngamma1p_e(Integer).val'
  end

  def test_invalid_input_raises
    # The double-argument helpers convert a and b with rb_Float, so an
    # unparseable String raises ArgumentError there, exactly as the
    # existing beta_inc does; nil and a wrong-typed x raise TypeError.
    assert_raise(ArgumentError) { GSL::Sf.beta_inc_Q('a', 1.0, 0.5) }
    assert_raise(TypeError) { GSL::Sf.beta_inc_Q_e(1.0, nil, 0.5) }
    assert_raise(TypeError) { GSL::Sf.beta_inc_Q(1.0, 2.0, 'x') }
    assert_raise(TypeError) { GSL::Sf.lngamma1p('x') }
    assert_raise(TypeError) { GSL::Sf.lngamma1p_e(nil) }
  end

  def test_wrong_arity_raises_argument_error
    assert_raise(ArgumentError) { GSL::Sf.beta_inc_Q(1.0, 2.0) }
    assert_raise(ArgumentError) { GSL::Sf.beta_inc_Q_e(1.0, 2.0, 0.5, 4.0) }
    assert_raise(ArgumentError) { GSL::Sf.lngamma1p() }
    assert_raise(ArgumentError) { GSL::Sf.lngamma1p_e(1.0, 2.0) }
  end
end
