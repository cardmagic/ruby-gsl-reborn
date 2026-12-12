require 'test_helper'

class BsplineGsl28Test < GSL::TestCase
  def setup
    omit 'GSL 2.8 B-splines are required' unless gsl_version_at_least?(2, 8)
  end

  def uniform_workspace(order = 4, ncontrol = 8, a = 0.0, b = 1.0)
    ws = GSL::BSpline.alloc_ncontrol(order, ncontrol)
    ws.init_uniform(a, b)
    ws
  end

  def ones(n)
    v = GSL::Vector.alloc(n)
    n.times { |i| v[i] = 1.0 }
    v
  end

  def linspace(n, a, b)
    v = GSL::Vector.alloc(n)
    n.times { |i| v[i] = a + (b - a) * i / (n - 1.0) }
    v
  end

  def test_alloc_ncontrol_and_partition_of_unity
    ws = uniform_workspace
    assert_equal 4, ws.order
    assert_equal 8, ws.ncontrol
    assert_equal 8, ws.ncoeffs
    assert_equal ws.ncontrol - ws.order + 2, ws.nbreak

    coeffs = ones(ws.ncontrol)
    [0.0, 0.2, 0.5, 1.0].each do |x|
      basis, istart = ws.basis(x)
      assert_equal ws.order, basis.size
      assert_operator istart, :>=, 0
      assert_operator istart, :<=, ws.ncontrol - ws.order
      assert_in_delta 1.0, basis.sum, 1e-12

      full = ws.eval_basis(x)
      assert_equal ws.ncontrol, full.size
      assert_in_delta 1.0, full.sum, 1e-12
      assert_in_delta 1.0, ws.calc(x, coeffs), 1e-12
      assert_in_delta 0.0, ws.calc_deriv(x, coeffs, 1), 1e-10
    end

    integrals = ws.basis_integ(0.0, 1.0)
    assert_equal ws.ncontrol, integrals.size
    assert_in_delta 1.0, integrals.sum, 1e-10
    assert_in_delta 1.0, ws.calc_integ(0.0, 1.0, coeffs), 1e-10
  end

  def test_basis_derivatives_and_vector_calc
    ws = uniform_workspace
    dB, istart = ws.basis_deriv(0.3, 1)
    assert_equal ws.order, dB.size1
    assert_equal 2, dB.size2
    assert_operator istart, :>=, 0

    full = ws.eval_deriv_basis(0.3, 0)
    assert_equal ws.ncontrol, full.size1
    assert_equal 1, full.size2
    assert_in_delta 1.0, ws.ncontrol.times.sum { |i| full[i, 0] }, 1e-12

    rows = GSL::Matrix.alloc(2, ws.ncontrol)
    ws.ncontrol.times do |j|
      rows[0, j] = 1.0
      rows[1, j] = 2.0
    end
    value = ws.vector_calc(0.4, rows)
    deriv = ws.vector_calc_deriv(0.4, rows, 1)
    assert_in_delta 1.0, value[0], 1e-12
    assert_in_delta 2.0, value[1], 1e-12
    assert_in_delta 0.0, deriv[0], 1e-10
    assert_in_delta 0.0, deriv[1], 1e-10
    assert_raise(ArgumentError) { ws.basis_deriv(0.4, ws.order) }
  end

  def test_knot_initializers_and_find_interval
    breaks = GSL::Vector.alloc([0.0, 0.25, 0.5, 0.75, 1.0])
    augmented = GSL::BSpline.alloc(4, breaks.size)
    augmented.init_augment(breaks)
    assert_equal 0.0, augmented.breakpoint(0)
    assert_in_delta 1.0, augmented.breakpoint(augmented.nbreak - 1), 1e-15

    periodic = GSL::BSpline.alloc_ncontrol(4, 10)
    periodic.init_periodic(0.0, 2.0 * Math::PI)
    inside, flag = periodic.find_interval(1.0)
    below, below_flag = periodic.find_interval(-20.0)
    above, above_flag = periodic.find_interval(20.0)
    assert_equal 0, flag
    assert_operator inside, :>=, 0
    assert_equal(-1, below_flag)
    assert_equal 0, below
    assert_equal 1, above_flag
    assert_operator above, :>=, 0

    sites = linspace(8, 0.0, 1.0)
    interp = GSL::BSpline.alloc_ncontrol(4, sites.size)
    interp.init_interp(sites)
    colloc = interp.col_interp(sites)
    assert_equal sites.size, colloc.size1
    assert_equal 3 * (interp.order - 1) + 1, colloc.size2

    greville = linspace(6, 0.0, 1.0)
    ws = GSL::BSpline.alloc_ncontrol(2, greville.size)
    abserr = ws.init_greville(greville)
    assert_operator abserr, :>=, 0.0
    assert_operator abserr, :<, 1e-8
  end

  def test_least_squares_gram_and_projection
    ws = uniform_workspace(4, 8, 0.0, 1.0)
    x = linspace(40, 0.0, 1.0)
    y = GSL::Vector.alloc(x.size)
    x.size.times { |i| y[i] = x[i] * x[i] }
    weights = ones(x.size)

    coeffs, chisq = ws.lssolve(x, y)
    assert_equal ws.ncontrol, coeffs.size
    assert_operator chisq, :<, 1e-6
    assert_in_delta 0.25, ws.calc(0.5, coeffs), 1e-4

    weighted, wchisq = ws.wlssolve(x, y, weights)
    assert_in_delta chisq, wchisq, 1e-8
    ws.ncontrol.times { |i| assert_in_delta coeffs[i], weighted[i], 1e-8 }

    nil_weighted, _nchisq = ws.wlssolve(x, y, nil)
    ws.ncontrol.times { |i| assert_in_delta coeffs[i], nil_weighted[i], 1e-8 }

    xty, xtx = ws.lsnormal(x, y, nil)
    assert_equal ws.ncontrol, xty.size
    assert_equal ws.ncontrol, xtx.size1
    assert_equal ws.order, xtx.size2

    residuals = ws.residuals(x, y, coeffs)
    assert_equal y.size, residuals.size
    assert_operator residuals.to_a.map(&:abs).max, :<, 1e-3

    cov = ws.covariance
    rcond = ws.rcond
    assert_equal ws.ncontrol, cov.size1
    assert_equal ws.ncontrol, cov.size2
    assert_operator rcond, :>, 0.0
    assert_operator rcond, :<=, 1.0
    ws.ncontrol.times { |i| assert_operator cov[i, i], :>, 0.0 }
    assert_raise(GSL::ERROR::EBADLEN) { ws.covariance(GSL::Matrix.alloc(2, 2)) }
    assert_raise(GSL::ERROR::EBADLEN) { ws.rcond(GSL::Matrix.alloc(2, 2)) }
  end

  def test_covariance_accepts_the_factored_matrix
    ws = uniform_workspace
    x = linspace(30, 0.0, 1.0)
    y = ones(x.size)
    ws.lssolve(x, y)
    cov = ws.covariance
    same = ws.covariance
    assert_equal cov.size1, same.size1
    assert_operator ws.rcond, :>, 0.0
  end

  def test_gram_oprod_and_projection
    ws = uniform_workspace
    gram = ws.gram(0)
    assert_equal ws.ncontrol, gram.size1
    assert_equal ws.order, gram.size2
    assert_operator gram[0, 0], :>, 0.0

    outer = ws.oprod(0, 0.4)
    assert_equal gram.size1, outer.size1
    assert_equal gram.size2, outer.size2
    assert_operator outer.to_a.flatten.map(&:abs).max, :>, 0.0

    f = GSL::Function.alloc { |_x| 1.0 }
    rhs = ws.proj_rhs(f)
    assert_equal ws.ncontrol, rhs.size
    assert_in_delta 1.0, rhs.sum, 1e-8
  end

  def test_periodic_least_squares
    ws = GSL::BSpline.alloc_ncontrol(4, 12)
    ws.init_periodic(0.0, 2.0 * Math::PI)
    n = 48
    x = linspace(n, 0.0, 2.0 * Math::PI * (n - 1) / n.to_f)
    y = GSL::Vector.alloc(n)
    n.times { |i| y[i] = Math.sin(x[i]) }

    coeffs, chisq = ws.plssolve(x, y)
    assert_equal ws.ncontrol, coeffs.size
    assert_operator chisq, :<, 1e-4
    assert_in_delta 1.0, ws.calc(0.5 * Math::PI, coeffs), 1e-3

    weighted, _wchisq = ws.pwlssolve(x, y, ones(n))
    assert_in_delta ws.calc(1.0, coeffs), ws.calc(1.0, weighted), 1e-8

    r, qty, rnorm = ws.plsqr(x, y, nil)
    nindep = ws.ncontrol - ws.order + 1
    assert_equal nindep, r.size1
    assert_equal nindep, r.size2
    assert_equal nindep, qty.size
    assert_operator rnorm, :>=, 0.0
    assert_operator rnorm, :<, 1e-2
  end

  def test_cubic_hermite_interpolation
    n = 6
    x = linspace(n, 0.0, 1.0)
    y = GSL::Vector.alloc(n)
    dy = GSL::Vector.alloc(n)
    n.times do |i|
      y[i] = x[i] * x[i]
      dy[i] = 2.0 * x[i]
    end
    ws = GSL::BSpline.alloc_ncontrol(4, 2 * n)
    ws.init_hermite(1, x)
    coeffs = ws.interp_chermite(x, y, dy)
    assert_equal 2 * n, coeffs.size
    n.times do |i|
      assert_in_delta y[i], ws.calc(x[i], coeffs), 1e-10
      assert_in_delta dy[i], ws.calc_deriv(x[i], coeffs, 1), 1e-8
    end
  end

  def test_rejects_bad_arguments
    assert_raise(ArgumentError) { GSL::BSpline.alloc_ncontrol(0, 4) }
    assert_raise(ArgumentError) { GSL::BSpline.alloc_ncontrol(4, 3) }
    ws = GSL::BSpline.alloc_ncontrol(4, 6)
    assert_raise(ArgumentError) { ws.init_uniform(1.0, 1.0) }
    assert_raise(ArgumentError) { ws.init_periodic(2.0, -1.0) }
    assert_raise(TypeError) { ws.calc(0.2, [1, 2, 3]) }
    assert_raise(TypeError) { ws.proj_rhs(proc { 1.0 }) }
  end
end
