require 'test_helper'

# GSL 2.8 added SVD solvers that operate directly on the singular value
# decomposition factors: gsl_linalg_SV_solve2 (a solve with singular value
# truncation) and gsl_linalg_SV_lssolve (Tikhonov-regularized least
# squares). GSL::Linalg::SV.solve2 and GSL::Linalg::SV.lssolve bind
# those two functions.
class LinalgSvSolve2Test < GSL::TestCase

  def setup
    omit 'GSL 2.8 or later is required' unless gsl_version_at_least?(2, 8)
  end

  # The well-conditioned square example from test_SV_solve in
  # linalg_test.rb. The exact solution of m * x = b is x = [8/5, 9/5].
  def square_svd
    m = GSL::Matrix.alloc([2.0, 1.0], [1.0, 3.0])
    b = GSL::Vector[5.0, 7.0]
    u, v, s = GSL::Linalg::SV.decomp(m)
    [m, b, u, v, s]
  end

  # An overdetermined system whose right-hand side lies outside the
  # column space of m. The least-squares solution is x = [4/3, -1/2]
  # with residual norm sqrt(1/6).
  def overdetermined_svd
    m = GSL::Matrix.alloc([1.0, 1.0], [1.0, 2.0], [1.0, 3.0])
    b = GSL::Vector[1.0, 0.0, 0.0]
    u, v, s = GSL::Linalg::SV.decomp(m)
    [m, b, u, v, s]
  end

  def test_solve2_square_system
    m, b, u, v, s = square_svd
    x = GSL::Linalg::SV.solve2(0.0, u, v, s, b)

    assert_kind_of GSL::Vector, x
    assert_equal 2, x.size
    result = m * x
    assert_in_delta b[0], result[0], 1e-10
    assert_in_delta b[1], result[1], 1e-10
  end

  def test_solve2_overdetermined_least_squares
    m, b, u, v, s = overdetermined_svd
    x = GSL::Linalg::SV.solve2(0.0, u, v, s, b)

    assert_in_delta 4.0 / 3.0, x[0], 1e-10
    assert_in_delta(-1.0 / 2.0, x[1], 1e-10)

    # the residual m * x - b is orthogonal to the columns of m
    r = m * x - b
    col1 = GSL::Vector[1.0, 1.0, 1.0]
    col2 = GSL::Vector[1.0, 2.0, 3.0]
    assert_in_delta 0.0, r.dot(col1), 1e-9
    assert_in_delta 0.0, r.dot(col2), 1e-9
  end

  # solve2's defining feature: singular values at most tol times the
  # largest are truncated. The singular values of diag(1, 0.1) are 1
  # and 0.1, so tol = 0.5 truncates the second direction.
  def test_solve2_truncates_small_singular_values
    m = GSL::Matrix.alloc([1.0, 0.0], [0.0, 0.1])
    b = GSL::Vector[1.0, 1.0]
    u, v, s = GSL::Linalg::SV.decomp(m)

    x_full = GSL::Linalg::SV.solve2(0.0, u, v, s, b)
    assert_in_delta 1.0, x_full[0], 1e-10
    assert_in_delta 10.0, x_full[1], 1e-9

    x_trunc = GSL::Linalg::SV.solve2(0.5, u, v, s, b)
    assert_in_delta 1.0, x_trunc[0], 1e-10
    assert_in_delta 0.0, x_trunc[1], 1e-10
  end

  # the factors may be views; Data_Get_Matrix/Data_Get_Vector unwrap them
  # and RB_GC_GUARD keeps the view objects alive across the GSL call
  def test_solve2_accepts_views
    m, b, u, v, s = square_svd

    u_view = u.submatrix(0, 0, 2, 2)
    v_view = v.submatrix(0, 0, 2, 2)
    s_view = s.subvector(0, 2)
    b_view = b.subvector(0, 2)

    x = GSL::Linalg::SV.solve2(0.0, u_view, v_view, s_view, b_view)
    result = m * x
    assert_in_delta b[0], result[0], 1e-10
    assert_in_delta b[1], result[1], 1e-10

    x2, rnorm = GSL::Linalg::SV.lssolve(0.0, u_view, v_view, s_view, b_view)
    result = m * x2
    assert_in_delta b[0], result[0], 1e-10
    assert_in_delta b[1], result[1], 1e-10
    assert_in_delta 0.0, rnorm, 1e-12

    # repeat with GC pressure between calls to shake out view lifetimes
    20.times do
      GC.start
      xv = GSL::Linalg::SV.solve2(0.0, u.submatrix(0, 0, 2, 2),
                                  v.submatrix(0, 0, 2, 2),
                                  s.subvector(0, 2), b.subvector(0, 2))
      assert_in_delta b[0], (m * xv)[0], 1e-10
    end
  end

  def test_lssolve_square_system
    m, b, u, v, s = square_svd
    x, rnorm = GSL::Linalg::SV.lssolve(0.0, u, v, s, b)

    assert_kind_of GSL::Vector, x
    assert_instance_of Float, rnorm
    result = m * x
    assert_in_delta b[0], result[0], 1e-10
    assert_in_delta b[1], result[1], 1e-10
    # a square nonsingular system is solved exactly, so the residual vanishes
    assert_in_delta 0.0, rnorm, 1e-12
  end

  def test_lssolve_overdetermined_positive_rnorm
    m, b, u, v, s = overdetermined_svd
    x, rnorm = GSL::Linalg::SV.lssolve(0.0, u, v, s, b)

    # b lies outside col(m), so the residual norm is positive
    assert_operator rnorm, :>, 0.0
    assert_in_delta Math.sqrt(1.0 / 6.0), rnorm, 1e-9

    # the same least-squares solution SV.solve2 returns
    x2 = GSL::Linalg::SV.solve2(0.0, u, v, s, b)
    assert_in_delta x2[0], x[0], 1e-10
    assert_in_delta x2[1], x[1], 1e-10
  end

  def test_lssolve_positive_lambda_regulates
    m, b, u, v, s = square_svd
    x0, = GSL::Linalg::SV.lssolve(0.0, u, v, s, b)
    # With lambda = 2.0, lssolve minimizes ||m x - b||^2 + lambda^2 ||x||^2,
    # i.e. x = (m^T m + 4 I)^-1 m^T b. For this example that is exactly
    # [108/101, 149/101]; the residual b - m x is [140/101, 152/101] with
    # norm sqrt(42704)/101. A non-unit lambda also catches any confusion
    # between lambda and its square (lambda = 1.0 would not).
    x1, rnorm1 = GSL::Linalg::SV.lssolve(2.0, u, v, s, b)

    assert_in_delta 108.0 / 101.0, x1[0], 1e-10
    assert_in_delta 149.0 / 101.0, x1[1], 1e-10
    assert_in_delta Math.sqrt(42704.0) / 101.0, rnorm1, 1e-10

    # Tikhonov regularization shrinks x toward zero ...
    assert_operator x1.norm, :<, x0.norm
    # ... so the square system then has a nonzero residual
    assert_operator rnorm1, :>, 0.0
  end

  def test_solve2_errors
    m, b, u, v, s = square_svd

    # wrong arity
    assert_raise(ArgumentError) { GSL::Linalg::SV.solve2(0.0, u, v, s) }
    assert_raise(ArgumentError) { GSL::Linalg::SV.solve2(0.0, u, v, s, b, 0.0) }

    # non-numeric tol
    assert_raise(TypeError) { GSL::Linalg::SV.solve2(nil, u, v, s, b) }
    assert_raise(TypeError) { GSL::Linalg::SV.solve2('0.0', u, v, s, b) }

    # negative tol
    assert_raise(ArgumentError) { GSL::Linalg::SV.solve2(-1.0, u, v, s, b) }

    # wrong argument types
    assert_raise(TypeError) { GSL::Linalg::SV.solve2(0.0, [2.0, 1.0], v, s, b) }
    assert_raise(TypeError) { GSL::Linalg::SV.solve2(0.0, u, [1.0, 0.0], s, b) }
    assert_raise(TypeError) { GSL::Linalg::SV.solve2(0.0, u, v, [1.0, 2.0], b) }
    assert_raise(TypeError) { GSL::Linalg::SV.solve2(0.0, u, v, s, [5.0, 7.0]) }

    # mismatched sizes
    assert_raise(ArgumentError) do
      GSL::Linalg::SV.solve2(0.0, u, v, GSL::Vector[1.0], b)
    end
    assert_raise(ArgumentError) do
      GSL::Linalg::SV.solve2(0.0, u, GSL::Matrix.alloc([1.0, 0.0, 0.0],
                                                       [0.0, 1.0, 0.0]), s, b)
    end
    assert_raise(ArgumentError) do
      GSL::Linalg::SV.solve2(0.0, u,
                             GSL::Matrix.alloc([1.0, 0.0, 0.0],
                                               [0.0, 1.0, 0.0],
                                               [0.0, 0.0, 1.0]), s, b)
    end
    assert_raise(ArgumentError) do
      GSL::Linalg::SV.solve2(0.0, u, v, s, GSL::Vector[5.0, 7.0, 9.0])
    end
  end

  def test_lssolve_errors
    m, b, u, v, s = square_svd

    # wrong arity
    assert_raise(ArgumentError) { GSL::Linalg::SV.lssolve(0.0, u, v, s) }
    assert_raise(ArgumentError) { GSL::Linalg::SV.lssolve(0.0, u, v, s, b, 0.0) }

    # non-numeric lambda
    assert_raise(TypeError) { GSL::Linalg::SV.lssolve(nil, u, v, s, b) }
    assert_raise(TypeError) { GSL::Linalg::SV.lssolve('x', u, v, s, b) }

    # negative lambda
    assert_raise(ArgumentError) { GSL::Linalg::SV.lssolve(-0.5, u, v, s, b) }

    # wrong argument types
    assert_raise(TypeError) { GSL::Linalg::SV.lssolve(0.0, [2.0, 1.0], v, s, b) }
    assert_raise(TypeError) { GSL::Linalg::SV.lssolve(0.0, u, v, [1.0, 2.0], b) }
    assert_raise(TypeError) { GSL::Linalg::SV.lssolve(0.0, u, v, s, [5.0, 7.0]) }

    # mismatched sizes
    assert_raise(ArgumentError) do
      GSL::Linalg::SV.lssolve(0.0, u, v, GSL::Vector[1.0], b)
    end
    assert_raise(ArgumentError) do
      GSL::Linalg::SV.lssolve(0.0, u, v, s, GSL::Vector[5.0, 7.0, 9.0])
    end
  end

  # Regression: degenerate empty factors (U 1x0, V 0x0, empty S) must be
  # rejected before reaching GSL. With N == 0, gsl_linalg_SV_solve2 calls
  # BLAS with an invalid leading dimension (process abort on macOS) and
  # gsl_linalg_SV_lssolve raises an internal GSL error that would longjmp
  # past the workspace cleanup (leak).
  def test_degenerate_empty_factors_raise
    u = GSL::Matrix[[]]                            # 1 x 0
    v = GSL::Matrix.diagonal(GSL::Vector.alloc(0)) # 0 x 0
    s = GSL::Vector.alloc(0)
    b = GSL::Vector[1.0]

    assert_raise(ArgumentError) do
      GSL::Linalg::SV.solve2(0.0, u, v, s, b)
    end
    assert_raise(ArgumentError) do
      GSL::Linalg::SV.lssolve(0.0, u, v, s, b)
    end
  end
end
